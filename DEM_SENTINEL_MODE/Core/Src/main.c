/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* --- SYSTEM STATE DEFINITIONS --- */
#define SYSTEM_STATE_UNKNOWN   0  // Initial state or power-on reset
#define SYSTEM_STATE_RUNNING   1  // Normal operating mode
#define SYSTEM_STATE_SLEEPING  2  // Low-power STOP mode

/* --- TIMING & THRESHOLDS --- */
#define SLEEP_CYCLE_LIMIT      20 // Enter sleep mode after this many loops
#define WWDG_MIN_DELAY_MS      150 // Below this delay, WWDG triggers "Early" reset
#define WWDG_MAX_DELAY_MS      450 // Above this delay, WWDG triggers "Late" reset
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

IWDG_HandleTypeDef hiwdg;

UART_HandleTypeDef huart1;

WWDG_HandleTypeDef hwwdg;

/* USER CODE BEGIN PV */
/* --- NO-INIT SECTION ---
 * This variable is stored in a specific RAM section that is NOT initialized
 * at startup. It retains its value across resets (excluding power cycles).
 * Ensure your linker script (.ld) is configured for the '.noinit' section.
 */
uint32_t __attribute__((section(".noinit"))) Saved_System_State;

/* --- RUNTIME VARIABLES --- */
uint16_t adc_ldr_value = 0;      // Raw ADC value from LDR (0-4095)
uint32_t active_delay_ms = 0;    // Calculated delay based on ambient light
uint8_t sleep_cycle_counter = 0;    // Counter to track when to enter sleep mode
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_IWDG_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_WWDG_Init(void);
/* USER CODE BEGIN PFP */
/**
 * @brief  Redirects printf output to the UART peripheral.
 * @param  file, ptr, len: Standard parameters for _write.
 * @retval Number of characters sent.
 */
int _write(int file, char *ptr, int len);

/**
 * @brief  Analyzes the Reset Cause Register (RCC_CSR) to determine
 * why the system restarted (Watchdog, Power-on, etc.).
 * @param  None
 * @retval None
 */
void Analyze_Reset_Cause(void);

/**
 * @brief  Enters the Low Power STOP mode safely.
 * @param  None
 * @retval None
 */
void Enter_Safe_Stop_Mode(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_IWDG_Init();
  MX_USART1_UART_Init();
  MX_WWDG_Init();
  /* USER CODE BEGIN 2 */
	// 1. Perform System Autopsy (Check why we reset previously)
	Analyze_Reset_Cause();

	// 2. Mark system as RUNNING (Safe state)
	Saved_System_State = SYSTEM_STATE_RUNNING;

	printf("--------------------------------------------------\r\n");
	printf("[SYS]  System Active. Monitoring Light Levels...\r\n");
	printf("[GOAL] Keep Delay between %dms and %dms.\r\n", WWDG_MIN_DELAY_MS,
	WWDG_MAX_DELAY_MS);
	printf("--------------------------------------------------\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
	while (1) {

		HAL_ADC_Start(&hadc1);
		HAL_ADC_PollForConversion(&hadc1, 10);
		adc_ldr_value = HAL_ADC_GetValue(&hadc1); // Value: 0 (Dark) to 4095 (Bright)

		/* --- STEP B: CALCULATE WORKLOAD DELAY --- */
		/* * Formula Logic:
		 * LDR = 0    => 40ms  (FAIL: Too Fast, <139ms)
		 * LDR = 1000 => 165ms (OK: Safe Zone)
		 * LDR = 4000 => 540ms (FAIL: Too Slow, >524ms)
		 */
		active_delay_ms = 40 + (adc_ldr_value / 8);

		// Log status to UART for debugging
		printf("LDR: %04d | Delay: %03lu ms | Status: ", adc_ldr_value,
				active_delay_ms);

		if (active_delay_ms < WWDG_MIN_DELAY_MS) {
			printf("FAIL [TOO FAST/DARK] -> Risk of Early WWDG Reset\r\n");
		} else if (active_delay_ms > WWDG_MAX_DELAY_MS) {
			printf("FAIL [TOO SLOW/BRIGHT] -> Risk of Late WWDG Reset\r\n");
		} else {
			printf("OK   [SAFE ZONE]\r\n");
		}

		/* --- STEP C: EXECUTE WORKLOAD --- */
		// Blink LED to indicate activity
		HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_2);

		// Simulate processing time based on Light Level
		HAL_Delay(active_delay_ms);

		/* --- STEP D: REFRESH WATCHDOGS --- */
		/* * CRITICAL MOMENT:
		 * If we are too fast (<303ms), WWDG counter > Window Value => RESET.
		 * If we are too slow (>524ms), WWDG counter reached 0x3F => RESET (Happened before this line).
		 */
		HAL_WWDG_Refresh(&hwwdg);
		HAL_IWDG_Refresh(&hiwdg);

		/* --- STEP E: SLEEP MODE TEST LOGIC --- */
		sleep_cycle_counter++;

		if (sleep_cycle_counter >= SLEEP_CYCLE_LIMIT) {
			printf("\r\n[WARN] SLEEP CYCLE REACHED! Entering STOP Mode...\r\n");
			printf("[INFO] Press the BUTTON within 8 seconds to wake up!\r\n");

			// Wait briefly for UART transmission to complete
			HAL_Delay(100);

			// Mark state as SLEEPING for autopsy
			Saved_System_State = SYSTEM_STATE_SLEEPING;

			// Final refresh before sleep
			HAL_IWDG_Refresh(&hiwdg);

			HAL_GPIO_WritePin(GPIOD, GPIO_PIN_2, GPIO_PIN_RESET);

		    __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_2);
		    NVIC_ClearPendingIRQ(EXTI2_3_IRQn);

			// Suspend Tick to prevent SysTick interrupts from waking us immediately
			HAL_SuspendTick();

			// Enter STOP Mode (CPU Halted, IWDG Running, WWDG Frozen)
			HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

			/* ================= SYSTEM SLEEPS HERE ================= */
			/* If Button is pressed -> Wake up and continue below.    */
			/* If not pressed -> IWDG Timeout -> RESET.               */
			/* ====================================================== */

			// --- WAKE UP ROUTINE ---
			HAL_ResumeTick();       // Restart SysTick
			SystemClock_Config(); // RESTORE CLOCKS (Critical: HSI -> PLL 64MHz)

			// Immediately kick the dog!
			HAL_IWDG_Refresh(&hiwdg);

			Saved_System_State = SYSTEM_STATE_RUNNING;
			sleep_cycle_counter = 0;

			printf(
					"\r\n[SUCC] WAKEUP SUCCESSFUL! Clocks restored. Continuing...\r\n\r\n");
		}

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	}
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
  RCC_OscInitStruct.PLL.PLLN = 16;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.LowPowerAutoPowerOff = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc1.Init.SamplingTimeCommon1 = ADC_SAMPLETIME_160CYCLES_5;
  hadc1.Init.SamplingTimeCommon2 = ADC_SAMPLETIME_160CYCLES_5;
  hadc1.Init.OversamplingMode = DISABLE;
  hadc1.Init.TriggerFrequencyMode = ADC_TRIGGER_FREQ_HIGH;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_5;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLINGTIME_COMMON_1;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */
	if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK) {
		Error_Handler();
	}
  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief IWDG Initialization Function
  * @param None
  * @retval None
  */
static void MX_IWDG_Init(void)
{

  /* USER CODE BEGIN IWDG_Init 0 */

  /* USER CODE END IWDG_Init 0 */

  /* USER CODE BEGIN IWDG_Init 1 */

  /* USER CODE END IWDG_Init 1 */
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_256;
  hiwdg.Init.Window = 4095;
  hiwdg.Init.Reload = 1000;
  if (HAL_IWDG_Init(&hiwdg) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN IWDG_Init 2 */

  /* USER CODE END IWDG_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief WWDG Initialization Function
  * @param None
  * @retval None
  */
static void MX_WWDG_Init(void)
{

  /* USER CODE BEGIN WWDG_Init 0 */

  /* USER CODE END WWDG_Init 0 */

  /* USER CODE BEGIN WWDG_Init 1 */

  /* USER CODE END WWDG_Init 1 */
  hwwdg.Instance = WWDG;
  hwwdg.Init.Prescaler = WWDG_PRESCALER_128;
  hwwdg.Init.Window = 110;
  hwwdg.Init.Counter = 127;
  hwwdg.Init.EWIMode = WWDG_EWI_ENABLE;
  if (HAL_WWDG_Init(&hwwdg) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN WWDG_Init 2 */

  /* USER CODE END WWDG_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_2, GPIO_PIN_RESET);

  /*Configure GPIO pin : PB2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PD2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI2_3_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI2_3_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/**
 * @brief  Retargets the C library printf function to the UART.
 * @note   This function is called automatically by printf.
 */
int _write(int file, char *ptr, int len) {
	// Transmit data via UART1 with a 100ms timeout
	HAL_UART_Transmit(&huart1, (uint8_t*) ptr, len, 100);
	return len;
}

/**
 * @brief  Checks the Reset Control Register (CSR) to determine the cause of the system reset.
 * Distinguishes between Watchdog failures (IWDG/WWDG) and normal power-on.
 */
void Analyze_Reset_Cause(void) {
	printf("\r\n==================================================\r\n");
	printf("[BOOT] System Initialization Routine...\r\n");

	/* Check 1: Independent Watchdog (IWDG) Reset Flag */
	if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST)) {
		/* Differentiate between "Sleep Timeout" and "Runtime Freeze" */
		if (Saved_System_State == SYSTEM_STATE_SLEEPING) {
			printf("[ALARM] RESET CAUSE: IWDG Timeout in STOP Mode.\r\n");
			printf(
					"        FAIL: Operator did not wake the system within 8 seconds.\r\n");
		} else {
			printf("[ERROR] RESET CAUSE: IWDG Timeout in RUN Mode.\r\n");
			printf(
					"        FAIL: Unexpected system freeze or infinite loop detected.\r\n");
		}

		// Clear flags so we don't detect the same error on the next clean boot
		__HAL_RCC_CLEAR_RESET_FLAGS();
	}

	/* Check 2: Window Watchdog (WWDG) Reset Flag */
	else if (__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST)) {
		printf("[ERROR] RESET CAUSE: WWDG Window Violation.\r\n");
		printf(
				"        FAIL: Loop execution time was outside the safe window.\r\n");
		printf(
				"        DIAGNOSIS: LDR light level was too DARK (Fast) or too BRIGHT (Slow).\r\n");

		__HAL_RCC_CLEAR_RESET_FLAGS();
	}

	/* Check 3: Standard Power-On or User Pin Reset */
	else {
		printf(
				"[INFO]  RESET CAUSE: Power-On / NRST Pin / Software Reset.\r\n");
		printf("        System starting normally.\r\n");

		// Initialize the state variable to a safe default
		Saved_System_State = SYSTEM_STATE_UNKNOWN;
	}

	printf("==================================================\r\n\r\n");
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1) {
	}
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
