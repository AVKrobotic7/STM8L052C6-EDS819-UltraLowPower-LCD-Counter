#include "stm8l15x.h"

/* --- КОНСТАНТИ ЛІТЕР ТА МАСИВ СЛОВА --- */
#define CHAR_L     0x38
#define CHAR_E     0x79
#define CHAR_S     0x6D
#define CHAR_H     0x76
#define CHAR_A     0x77
#define CHAR_BLANK 0x00

/* Масив слова для зсуву */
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
uint8_t seg_E = 0, seg_D = 0, seg_H = 0;

/* --- ПРОТОТИПИ --- */
void Delay_ms(uint32_t ms);
void GPIO_Config(void);
void Display_Prepare(uint32_t value);
void Scroll_LESHA(void);
uint8_t Map_To_PortE(uint8_t mask);
uint8_t Map_To_PortD(uint8_t mask);

/* --- ЗАТРИМКА (16 МГц) --- */
void Delay_ms(uint32_t ms) {
    uint32_t d;
    /* Трохи зменшуємо множник для швидшої реакції */
    for (d = 0; d < (ms * 200); d++) { _asm("nop"); }
}

/* --- НАЛАШТУВАННЯ ПОРТІВ --- */
void GPIO_Config(void) {
    GPIO_Init(GPIOA, GPIO_Pin_4, GPIO_Mode_Out_PP_Low_Fast);   // BP (COM0)
    GPIO_Init(GPIOE, GPIO_Pin_All, GPIO_Mode_Out_PP_Low_Fast); // SEG1, SEG2
    GPIO_Init(GPIOD, 0x7F, GPIO_Mode_Out_PP_Low_Fast);         // SEG3 (PD0-PD6)

    GPIO_Init(GPIOB, GPIO_Pin_7, GPIO_Mode_In_PU_IT);
    EXTI_SetPinSensitivity(EXTI_Pin_7, EXTI_Trigger_Falling);
    
    enableInterrupts();
}

/* --- ФУНКЦІЇ МАПІНГУ СЕГМЕНТІВ --- */
uint8_t Map_To_PortE(uint8_t mask) {
    uint8_t r = 0;
    if (mask & 0x01) r |= (1 << 2); // A
    if (mask & 0x02) r |= (1 << 1); // B
    if (mask & 0x04) r |= (1 << 0); // C
    if (mask & 0x08) r |= (1 << 6); // D
    if (mask & 0x10) r |= (1 << 5); // E
    if (mask & 0x20) r |= (1 << 3); // F
    if (mask & 0x40) r |= (1 << 4); // G
    return r;
}

uint8_t Map_To_PortD(uint8_t mask) {
    uint8_t r = 0;
    if (mask & 0x01) r |= (1 << 6); // A
    if (mask & 0x02) r |= (1 << 5); // B
    if (mask & 0x04) r |= (1 << 4); // C
    if (mask & 0x08) r |= (1 << 3); // D
    if (mask & 0x10) r |= (1 << 2); // E
    if (mask & 0x20) r |= (1 << 0); // F
    if (mask & 0x40) r |= (1 << 1); // G
    return r;
}

/* --- ПІДГОТОВКА ДАНИХ ЛІЧИЛЬНИКА --- */
void Display_Prepare(uint32_t value) {
    uint8_t units = value % 10;
    uint8_t tens  = (value / 10) % 10;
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

        for (t = 0; t < 25; t++) { // ~500ms на кожен крок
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

    /* 2. Конфігурація портів */
    GPIO_Config();
    
    /* 3. Прокрутка імені */
    Scroll_LESHA();

    /* 4. Постійний цикл лічильника */
    while (1) {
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
