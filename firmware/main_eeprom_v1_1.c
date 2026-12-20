/*
 * main_eeprom_v1_1.c
 * Версія v1.1.0: Ультраекономічний лічильник імпульсів (0..199) на STM8L052C6 + EDS819
 * Додано: Апаратне збереження pulse_count у 256-byte Data EEPROM при зникненні живлення (PVD 2.85V)
 */

#include "stm8l15x.h"

/* --- АДРЕСИ ВНУТРІШНЬОЇ DATA EEPROM (256 БАЙТ: 0x1000..0x10FF) --- */
#define EEPROM_BASE_ADDR      ((uint32_t)0x1000)
#define EEPROM_MAGIC_ADDR     (EEPROM_BASE_ADDR + 0)  // 2 байти сигнатури 0xA55A
#define EEPROM_COUNT_ADDR     (EEPROM_BASE_ADDR + 2)  // 4 байти значення pulse_count
#define EEPROM_INV_ADDR       (EEPROM_BASE_ADDR + 6)  // 4 байти інверсної копії (~pulse_count)
#define EEPROM_MAGIC_KEY      ((uint16_t)0xA55A)

/* --- КОНСТАНТИ ЛІТЕР ТА МАСИВ СЛОВА --- */
#define CHAR_L     0x38
#define CHAR_E     0x79
#define CHAR_S     0x6D
#define CHAR_H     0x76
#define CHAR_A     0x77
#define CHAR_BLANK 0x00

const uint8_t LESHA_ARRAY[] = {
    CHAR_BLANK, CHAR_BLANK, CHAR_BLANK,
    CHAR_L, CHAR_E, CHAR_S, CHAR_H, CHAR_A,
    CHAR_BLANK, CHAR_BLANK, CHAR_BLANK
};

const uint8_t LCD_Codes[] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

/* --- ГЛОБАЛЬНІ ЗМІННІ --- */
volatile uint32_t pulse_count = 0;
volatile uint8_t  eeprom_saved_flag = 0;
uint8_t seg_E = 0, seg_D = 0, seg_H = 0;

/* --- ПРОТОТИПИ --- */
void Delay_ms(uint32_t ms);
void GPIO_Config(void);
void PVD_PowerFail_Config(void);
void EEPROM_Load_Count(void);
void EEPROM_Emergency_Save_Count(void);
void Display_Prepare(uint32_t value);
void Scroll_LESHA(void);
uint8_t Map_To_PortE(uint8_t mask);
uint8_t Map_To_PortD(uint8_t mask);

/* --- ЗАТРИМКА (16 МГц) --- */
void Delay_ms(uint32_t ms) {
    uint32_t d;
    for (d = 0; d < (ms * 200); d++) { _asm("nop"); }
}

/* --- ЗАВАНТАЖЕННЯ ЛІЧИЛЬНИКА З DATA EEPROM ПРИ СТАРТІ --- */
void EEPROM_Load_Count(void) {
    uint16_t magic = *(PointerAttr uint16_t *)EEPROM_MAGIC_ADDR;
    uint32_t val   = *(PointerAttr uint32_t *)EEPROM_COUNT_ADDR;
    uint32_t inv   = *(PointerAttr uint32_t *)EEPROM_INV_ADDR;

    if (magic == EEPROM_MAGIC_KEY && (val == ~inv) && val <= 199) {
        pulse_count = val;
    } else {
        pulse_count = 0; // Перший запуск плати або пошкоджений запис
    }
}

/* --- ЕКСТРЕНЕ ЗБЕРЕЖЕННЯ У DATA EEPROM ПРИ ЗНИКНЕННІ ЖИВЛЕННЯ (ВИКЛИКАЄТЬСЯ З PVD ISR) --- */
void EEPROM_Emergency_Save_Count(void) {
    uint32_t val = pulse_count;
    uint32_t inv = ~val;
    uint8_t i;

    if (eeprom_saved_flag) return; // Захист від повторного запису при дрижанні живлення
    eeprom_saved_flag = 1;

    // Розблоковуємо Data EEPROM (послідовність MASS ключів STM8L)
    FLASH->DUKR = 0xAE;
    FLASH->DUKR = 0x56;
    while ((FLASH->IAPSR & FLASH_IAPSR_DUL) == 0);

    // Записуємо сигнатуру 0xA55A (2 байти)
    *(PointerAttr uint8_t *)(EEPROM_MAGIC_ADDR)     = (uint8_t)(EEPROM_MAGIC_KEY >> 8);
    while ((FLASH->IAPSR & FLASH_IAPSR_EOP) == 0);
    *(PointerAttr uint8_t *)(EEPROM_MAGIC_ADDR + 1) = (uint8_t)(EEPROM_MAGIC_KEY & 0xFF);
    while ((FLASH->IAPSR & FLASH_IAPSR_EOP) == 0);

    // Записуємо pulse_count та інверсну копію ~pulse_count (побайтово, без стираючих циклів)
    for (i = 0; i < 4; i++) {
        *(PointerAttr uint8_t *)(EEPROM_COUNT_ADDR + i) = (uint8_t)(val >> (24 - i * 8));
        while ((FLASH->IAPSR & FLASH_IAPSR_EOP) == 0);

        *(PointerAttr uint8_t *)(EEPROM_INV_ADDR + i)   = (uint8_t)(inv >> (24 - i * 8));
        while ((FLASH->IAPSR & FLASH_IAPSR_EOP) == 0);
    }

    // Блокуємо Data EEPROM
    FLASH->IAPSR &= (uint8_t)(~FLASH_IAPSR_DUL);
}

/* --- НАЛАШТУВАННЯ ДЕТЕКТОРА ПАДІННЯ НАПРУГИ PVD (ПОРІГ 2.85 В) --- */
void PVD_PowerFail_Config(void) {
    PWR_PVDLevelConfig(PWR_PVDLevel_2V85); // Спрацює, як тільки напруга впаде нижче 2.85 В
    PWR_PVDCmd(ENABLE);
    PWR_PVDITConfig(ENABLE);
}

/* --- НАЛАШТУВАННЯ ПОРТІВ --- */
void GPIO_Config(void) {
    GPIO_Init(GPIOA, GPIO_Pin_4, GPIO_Mode_Out_PP_Low_Fast);   // BP (COM0)
    GPIO_Init(GPIOE, GPIO_Pin_All, GPIO_Mode_Out_PP_Low_Fast); // SEG1, SEG2
    GPIO_Init(GPIOD, 0x7F, GPIO_Mode_Out_PP_Low_Fast);         // SEG3 (PD0-PD6)

    // Вхід імпульсів (PB7) + кнопка скидання (наприклад, PC1 з підтяжкою)
    GPIO_Init(GPIOB, GPIO_Pin_7, GPIO_Mode_In_PU_IT);
    GPIO_Init(GPIOC, GPIO_Pin_1, GPIO_Mode_In_PU_No_IT);
    EXTI_SetPinSensitivity(EXTI_Pin_7, EXTI_Trigger_Falling);

    enableInterrupts();
}

/* --- ФУНКЦІЇ МАПІНГУ СЕГМЕНТІВ --- */
uint8_t Map_To_PortE(uint8_t mask) {
    uint8_t r = 0;
    if (mask & 0x01) r |= (1 << 2);
    if (mask & 0x02) r |= (1 << 1);
    if (mask & 0x04) r |= (1 << 0);
    if (mask & 0x08) r |= (1 << 6);
    if (mask & 0x10) r |= (1 << 5);
    if (mask & 0x20) r |= (1 << 3);
    if (mask & 0x40) r |= (1 << 4);
    return r;
}

uint8_t Map_To_PortD(uint8_t mask) {
    uint8_t r = 0;
    if (mask & 0x01) r |= (1 << 6);
    if (mask & 0x02) r |= (1 << 5);
    if (mask & 0x04) r |= (1 << 4);
    if (mask & 0x08) r |= (1 << 3);
    if (mask & 0x10) r |= (1 << 2);
    if (mask & 0x20) r |= (1 << 0);
    if (mask & 0x40) r |= (1 << 1);
    return r;
}

/* --- ПІДГОТОВКА ДАНИХ ЛІЧИЛЬНИКА (0..199) --- */
void Display_Prepare(uint32_t value) {
    if (value > 199) value = 199;
    uint8_t units    = value % 10;
    uint8_t tens     = (value / 10) % 10;
    uint8_t hundreds = (value / 100) % 10;

    seg_E = Map_To_PortE(LCD_Codes[tens]);
    seg_D = Map_To_PortD(LCD_Codes[units]);
    seg_H = (hundreds > 0) ? 0x80 : 0x00;
}

/* --- СКРОЛІНГ LESHA --- */
void Scroll_LESHA(void) {
    uint8_t step, t;
    for (step = 0; step < 9; step++) {
        uint8_t m1 = LESHA_ARRAY[step];
        uint8_t m2 = LESHA_ARRAY[step + 1];
        uint8_t m3 = LESHA_ARRAY[step + 2];

        seg_H = (m1 & 0x06) ? 0x80 : 0x00;
        seg_E = Map_To_PortE(m2);
        seg_D = Map_To_PortD(m3);

        for (t = 0; t < 25; t++) {
            GPIO_WriteBit(GPIOA, GPIO_Pin_4, RESET);
            GPIO_Write(GPIOE, (seg_E | seg_H));
            GPIO_Write(GPIOD, seg_D);
            Delay_ms(10);

            GPIO_WriteBit(GPIOA, GPIO_Pin_4, SET);
            GPIO_Write(GPIOE, ~(seg_E | seg_H));
            GPIO_Write(GPIOD, ~seg_D);
            Delay_ms(10);
        }
    }
}

/* --- ГОЛОВНИЙ ЦИКЛ --- */
void main(void) {
    /* 1. Налаштування HSE 16 MHz */
    CLK_DeInit();
    CLK_HSEConfig(CLK_HSE_ON);
    while (CLK_GetFlagStatus(CLK_FLAG_HSERDY) == RESET);
    CLK_SYSCLKSourceConfig(CLK_SYSCLKSource_HSE);
    CLK_SYSCLKDivConfig(CLK_SYSCLKDiv_1);

    /* 2. Відновлюємо лічильник із 256-byte Data EEPROM */
    EEPROM_Load_Count();

    /* 3. Конфігурація портів та апаратного детектора живлення PVD */
    GPIO_Config();
    PVD_PowerFail_Config();

    /* 4. Прокрутка імені */
    Scroll_LESHA();

    /* 5. Постійний цикл лічильника */
    while (1) {
        // Якщо натиснуто кнопку скидання (PC1 == 0) — обнуляємо лічильник і EEPROM
        if (GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_1) == RESET) {
            pulse_count = 0;
            eeprom_saved_flag = 0;
            EEPROM_Emergency_Save_Count();
            eeprom_saved_flag = 0;
        }

        // Коли живлення відновилось вище 2.85 В — знову дозволяємо автозбереження
        if (PWR_GetFlagStatus(PWR_FLAG_PVDOF) == RESET) {
            eeprom_saved_flag = 0;
        }

        Display_Prepare(pulse_count);

        GPIO_WriteBit(GPIOA, GPIO_Pin_4, RESET);
        GPIO_Write(GPIOE, (seg_E | seg_H));
        GPIO_Write(GPIOD, seg_D);
        Delay_ms(10);

        GPIO_WriteBit(GPIOA, GPIO_Pin_4, SET);
        GPIO_Write(GPIOE, ~(seg_E | seg_H));
        GPIO_Write(GPIOD, ~seg_D);
        Delay_ms(10);
    }
}
