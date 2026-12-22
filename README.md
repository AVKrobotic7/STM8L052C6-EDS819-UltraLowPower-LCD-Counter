# STM8L052C6-EDS819-UltraLowPower-LCD-Counter

🧮 **Mundus digitalis homines debiles reddet** 

## 🎯 Project Goal

**STM8L052C6-EDS819-UltraLowPower-LCD-Counter** is an ultra-low-power **2.5-digit (`0` to `199`)** digital pulse counter built around the **STM8L052C6** Value Line 8-bit microcontroller (`32 KB Flash`, `256-byte Data EEPROM`, integrated `LCD` controller, `RTC`, `Timers`, `USART`, `I2C`, `SPI`, `ADC`) and a bare static reflective glass **EDS819** segment LCD panel.

At power-up, the firmware runs a segment self-test scrolling banner (**`"LESHA"`**), then continuously counts falling-edge input pulses on `PB7` via external hardware interrupts (`EXTI7`) and renders the `0..199` readout with DC-free AC phase inversion.

---

## 📸 Hardware, Schematics & Display Photos

### EDS819 Glass LCD, Pinout Diagram & MCU

| EDS819 2.5-Digit Glass LCD | EDS819 Segment Pinout Schematic | Wiring Diagram (`2.5-Digit`) | STM8L052C6 Microcontroller |
| :---: | :---: | :---: | :---: |
| ![EDS819 LCD](docs/Digit_2_5.jpg) | ![EDS819 Schematic](docs/Digit_2_5shem.jpg) | ![Connection Diagram](docs/STM8S_2_5_digit_2L.jpg) | ![STM8L052C6 MCU](docs/ms1.jpg) |

*(Note: If `docs/ms1` has a `.jpg` or `.png` extension in your repository, update the filename to `docs/ms1.jpg` or `docs/ms1.png` accordingly.)*

### Assembled Hardware & Live Display Operation

| Prototype Board (`board1.jpg`) | Live Display — Self-Test (`board2.jpg`) | Live Display — Pulse Count (`board3.jpg`) |
| :---: | :---: | :---: |
| ![Board Photo 1](docs/board1.jpg) | ![Display Photo 1](docs/board2.jpg) | ![Display Photo 2](docs/board3.jpg) |

---

## 🔌 Hardware Architecture & Pin Mapping

| Peripheral / LCD Element | LCD / Signal Pin | STM8L052C6 Pin | GPIO / Peripheral Mode | Function |
| :--- | :--- | :--- | :--- | :--- |
| **EDS819 Backplane** | `COM0` (`BP`) | **`PA4`** | `Output Push-Pull Fast` | Common AC backplane phase driver (`0 / 1` toggle) |
| **EDS819 Hundreds (`1xx`)** | `1BC` (Half-Digit) | **`PE7`** (`0x80`) | `Output Push-Pull Fast` | Leading `"1"` segment (`value >= 100`) |
| **EDS819 Tens (`x8x`)** | `2A..2G` | **`PE0..PE6`** | `Output Push-Pull Fast` | `A=PE2, B=PE1, C=PE0, D=PE6, E=PE5, F=PE3, G=PE4` |
| **EDS819 Units (`xx8`)** | `3A..3G` | **`PD0..PD6`** | `Output Push-Pull Fast` | `A=PD6, B=PD5, C=PD4, D=PD3, E=PD2, F=PD0, G=PD1` |
| **Pulse Sensor Input** | `PULSE_IN` | **`PB7`** (`EXTI7`) | `Input Pull-Up + EXTI` | Falling-edge (`1 -> 0`) hardware interrupt counter |
| **LCD Bias Capacitor** | `VLCD` | `VLCD` Pin | `1 µF` ceramic to `GND` | Stabilizes internal step-up LCD voltage booster |
| **Power Supply** | `VDD` / `VSS` | `1.8 V – 3.6 V` / `GND` | Ultra-Low-Power Rail | Battery-friendly supply (`3.0 V` nominal) |

---

## ⚙️ STM8CubeMX Project Configuration

To configure the **STM8L052C6** in **STM8CubeMX** (or replicate the register setup in **STVD + Cosmic CXSTM8**):

1. **MCU Selection:**
   * Series: `STM8L`, Line: `STM8L052` (Value Line), Package: `LQFP48` (**`STM8L052C6T6`**).
2. **Clock Configuration (System & RTC/LCD Clocks):**
   * Main System Clock (`SYSCLK`): `16 MHz` (`HSE` or `HSI` with prescaler `/1`).
   * **LCD / RTC Clock Source (`RTCCLK`):** Enable `LSE` (`32.768 kHz` external crystal) or `LSI` (`38 kHz` internal RC) for ultra-low-power LCD frame timing.
3. **Hardware LCD Controller (`LCD` Peripheral — when using built-in peripheral mode):**
   * **Duty Cycle:** `Static` (for single `COM0` backplane glass like **EDS819**) or `1/2 Duty` (for 2-COM panels).
   * **Bias:** `No Bias / Static` (or `1/2 Bias` when operating in `1/2 Duty`).
   * **Voltage Source (`VLCD`):** `Internal Voltage Source` (with an external **`1 µF`** decoupling capacitor connected between the `VLCD` pin and `GND` for contrast regulation via `LCD_CR2`).
   * **Port Mask Registers (`LCD_PM`):** Set bits corresponding to active `SEG` lines to `1` so the LCD controller claims those pins and writes segment states directly into `LCD_RAM`.
4. **GPIO & External Interrupts (`PB7` + `GPIOA/D/E`):**
   * `PB7`: `GPIO_Input` with internal **`Pull-Up`** and **`EXTI` Falling Edge** sensitivity (`EXTI_Trigger_Falling`).
   * `PA4`, `PD0..PD6`, `PE0..PE7`: `GPIO_Output` Push-Pull for direct non-multiplexed static glass waveform generation.
5. **Debug Interface:**
   * **`SWIM`** (`PA0`) for **ST-LINK/V2**.

---

## 💻 Software Architecture (`main.c` & `stm8l15x_itc.c`)

### Top-Down Execution Diagram (Mermaid)

```mermaid
flowchart TD
    START(["Power-On / Reset<br/>STM8L052C6 (1.8V–3.6V, 16 MHz)"]) --> CLK_INIT["1. System Clock Initialization<br/>CLK_DeInit() → Enable 16 MHz Clock (/1)"]
    CLK_INIT --> GPIO_INIT["2. GPIO_Config() & EXTI Setup<br/>PA4 (COM0), PE0..7 (Tens+100s), PD0..6 (Units)<br/>PB7 Input Pull-Up + EXTI7 Falling Edge"]
    GPIO_INIT --> SPLASH["3. Power-On Self-Test: Scroll_LESHA()<br/>9-Step Horizontal Shift (~500 ms/step)<br/>AC Phase Toggle (COM0 0/1) on All Segments"]

    SPLASH --> MAIN_LOOP["4. Main Infinite Loop: while(1)"]
    MAIN_LOOP --> PREP["5. Display_Prepare(pulse_count)<br/>Extract Units, Tens, Hundreds (0..199)<br/>Map_To_PortE() & Map_To_PortD()"]
    PREP --> PHASE_A["6. AC Frame Half-Cycle A (10 ms)<br/>PA4 (COM0) = 0 | PortE = seg | PortD = seg"]
    PHASE_A --> PHASE_B["7. AC Frame Half-Cycle B (10 ms)<br/>PA4 (COM0) = 1 | PortE = ~seg | PortD = ~seg"]
    PHASE_B --> MAIN_LOOP

    EXTI_IRQ(["Async Hardware Interrupt<br/>EXTI_PORTB_IRQHandler (PB7 Falling Edge)"]) -.->|"Atomic Increment<br/>pulse_count++"| PREP
```

---

## 🔍 Detailed Technical Analysis

1. **STM8L Built-In LCD Controller Registers (`LCD_PM` & `LCD_RAM`) vs. Static GPIO AC Drive:**
   * The **STM8L052C6** integrates a dedicated hardware LCD controller governed by two core register banks:
     * **Port Mask Registers (`LCD_PM`):** Each bit enables a physical MCU pin as an analog `SEG` driver (`1 = LCD segment output`, `0 = standard GPIO`). For example, enabling `SEG20` and `SEG21` in `LCD_PM` routes segment waveforms directly from `LCD_RAM` bits `20` and `21` across active `COM` phases.
     * **Display Memory (`LCD_RAM`):** Holds the bit-mapped segment buffer; writing `0x00` to all `LCD_RAM` registers clears the entire glass instantaneously, while `LCD_CR2` adjusts contrast using the internal charge pump stabilized by a **`1 µF` capacitor on `VLCD`**.
   * Because the **EDS819** is a **static (`1 COM`) 2.5-digit glass display**, this firmware also demonstrates **zero-overhead direct GPIO AC phase driving**: `PA4` (`COM0`) toggles every `10 ms` (`50 Hz` frame rate), outputting true segment levels (`seg_E | seg_H`, `seg_D`) during the `COM0 = 0` half-cycle and bitwise-inverted levels (`~(seg_E | seg_H)`, `~seg_D`) during the `COM0 = 1` half-cycle. This guarantees **0.00 V net DC bias**, preventing electrochemical degradation of the liquid crystal fluid.
2. **PCB-Optimized Non-Sequential Pin Mapping (`Map_To_PortE` & `Map_To_PortD`):**
   * To simplify single-sided PCB routing between the MCU and the **EDS819** glass pins, standard 7-segment bitmasks (`A..G` from `LCD_Codes[]`) are remapped in software to match the physical pin order on `GPIOE` (`Tens` digit) and `GPIOD` (`Units` digit), while `PE7` (`0x80`) drives the leading half-digit `"1"` whenever `pulse_count >= 100` (`0..199` range).
3. **Zero-Latency Asynchronous Pulse Capture (`EXTI_PORTB_IRQHandler`):**
   * Input pulses on **`PB7`** trigger `EXTI_PORTB_IRQHandler` on every falling edge (`EXTI_Trigger_Falling`). The ISR executes only `pulse_count++` and clears `EXTI_IT_Pin7`, ensuring accurate counting even during the `Scroll_LESHA()` startup animation or AC phase delays.

---

---

## 💾 Optional Firmware `v1.1.0-eeprom`: Non-Volatile Power-Loss Counter Backup

An extended firmware variant (`firmware/main_eeprom_v1_1.c`) leverages the **STM8L052C6** built-in **256-byte Data EEPROM (`0x1000..0x10FF`)** and **Programmable Voltage Detector (PVD)** to preserve `pulse_count` across power outages without wearing out EEPROM write cycles:

* **Zero-Wear Runtime Operation:** During normal operation (`VDD = 3.0 V – 3.3 V`), `pulse_count` increments purely in SRAM (`0` EEPROM writes per pulse).
* **Hardware Brown-Out Trigger (`PVD @ 2.85 V`):** When `VDD` drops below `2.85 V`, `EXTIE_F_PVD_IRQHandler` fires immediately and writes the `0xA55A` magic signature, `pulse_count`, and its bitwise inverse (`~pulse_count`) into Data EEPROM (`0x1000..0x1009`) within ~3 ms using bulk capacitor reserve energy (`100 µF – 470 µF` across `VDD/VSS`).
* **Integrity-Verified Boot Restore & Manual Reset:** On power-up, `EEPROM_Load_Count()` validates both the magic key and inverted checksum before restoring the count; pulling **`PC1`** low resets the counter and updates EEPROM to `0`.



## 👨‍💻 Author & Platform

* **Author:** AVKrobotics 
* **Location:** Kyiv, Ukraine
* **Microcontroller:** STMicroelectronics **STM8L052C6** (Value Line, 8-bit Ultra-Low-Power MCU, `32 KB Flash`, `256 B Data EEPROM`, `RTC`, `LCD`, `1.8 V – 3.6 V`)
* **Display:** **EDS819** 2.5-Digit Static Reflective Segment Glass LCD (`0–199`)
* **IDE & Toolchain:** ST Visual Develop (**STVD**) + **Cosmic CXSTM8** Compiler + **STM8CubeMX**
* **Release Date:** December 20, 2026
