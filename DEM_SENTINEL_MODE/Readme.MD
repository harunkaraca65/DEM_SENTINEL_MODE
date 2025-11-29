# STM32 Sistem Güvenilirliği ve Watchdog Analizi - DEM_SENTINEL_MODE
# STM32 System Reliability & Watchdog Analysis - DEM_SENTINEL_MODE

---

## 🇹🇷 Türkçe - Algoritma Akışı

Bu proje, gömülü sistemlerde güvenilirliği sağlamak için **IWDG (Bağımsız Watchdog)** ve **WWDG (Pencereli Watchdog)** birimlerinin ileri seviye kullanımını gösterir. Sistem, LDR sensörü ile ortam ışığını ölçerek işlemci yükünü simüle eder ve hata durumlarını (System Autopsy) analiz eder.

**1. Sistem Başlatma ve Otopsi (System Autopsy):**
* Sistem açıldığında ilk iş olarak `RCC_CSR` (Reset Cause) kaydedicisi kontrol edilir.
* Sistemin neden yeniden başladığı (Güç verme, IWDG zaman aşımı veya WWDG pencere ihlali) tespit edilir ve UART üzerinden raporlanır.
* Bu sayede yazılımsal kilitlenmeler veya donanım hataları ayırt edilir.

**2. Ana Döngü ve Yük Simülasyonu:**
* ADC üzerinden LDR (ışık sensörü) değeri okunur.
* Bu değere göre dinamik bir `active_delay_ms` hesaplanır.
    * **Çok Karanlık:** Döngü çok hızlı çalışır -> **WWDG Erken Besleme Hatası** riski.
    * **Çok Aydınlık:** Döngü çok yavaş çalışır -> **WWDG Geç Besleme (Timeout)** riski.
    * **Normal Işık:** Güvenli pencere aralığı (Window) -> Sistem sağlıklı çalışır.

**3. Watchdog Yönetimi:**
* **WWDG:** Döngü süresinin belirli bir "pencere" (min-max süre) içinde kalmasını zorunlu kılar.
* **IWDG:** Sistemin tamamen donması durumunda (Hard Freeze) ana sigorta olarak çalışır.

**4. Uyku Modu ve Nöbetçi (Sentinel) Senaryosu:**
* Her 20 döngüde bir sistem **STOP** moduna girer.
* Bu modda işlemci durur ancak IWDG saymaya devam eder.
* Kullanıcı 8 saniye içinde butona basıp sistemi uyandırmazsa, IWDG sistemi resetler (Nöbetçi uyuyakaldı senaryosu).
* Butona basılırsa sistem uyanır, saat ayarlarını (Clock Config) geri yükler ve çalışmaya devam eder.

---

## 🇬🇧 English - Algorithm Flow

This project demonstrates advanced usage of **IWDG (Independent Watchdog)** and **WWDG (Window Watchdog)** to ensure system reliability in embedded applications. The system simulates processor load using an LDR sensor and analyzes error conditions (System Autopsy).

**1. System Initialization & Autopsy:**
* Upon startup, the `RCC_CSR` (Reset Cause) register is inspected immediately.
* The cause of the reset (Power-on, IWDG Timeout, or WWDG Window Violation) is identified and reported via UART.
* This distinguishes between software freezes, hardware faults, or normal boots.

**2. Main Loop & Load Simulation:**
* LDR (light sensor) value is read via ADC.
* A dynamic `active_delay_ms` is calculated based on light intensity.
    * **Too Dark:** Loop runs too fast -> Risk of **WWDG Early Refresh Fault**.
    * **Too Bright:** Loop runs too slow -> Risk of **WWDG Timeout**.
    * **Normal Light:** Safe window range -> System operates normally.

**3. Watchdog Management:**
* **WWDG:** Enforces that loop execution time remains within a specific "window" (min-max time).
* **IWDG:** Acts as the main fail-safe in case of a complete system freeze.

**4. Sleep Mode & Sentinel Scenario:**
* Every 20 cycles, the system enters **STOP** mode.
* In this mode, the CPU halts, but the IWDG continues counting.
* If the user does not wake the system by pressing the button within 8 seconds, the IWDG resets the system (Sentinel fell asleep scenario).
* If the button is pressed, the system wakes up, restores clock configurations, and resumes operation.