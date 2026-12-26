// Pin numbers for the nano-g431: 0 to 13 and A0 to A7 are the header pins.
#pragma once

// Header pin by port, from the schematic.
#define PC11 0
#define PC10 1
#define PB11 2
#define PA8 3
#define PB8 4
#define PB9 5
#define PA9 6
#define PB12 7
#define PB15 8
#define PC6 9
#define PA10 10
#define PB5 11
#define PB4 12
#define PB3 13
#define PA4 PIN_A0
#define PA1 PIN_A1
#define PA3 PIN_A2
#define PA0 PIN_A3
#define PB7 PIN_A4
#define PA15 PIN_A5
#define PA7 PIN_A6
#define PB0 PIN_A7
#define PC13 22  // BOOT button, high when pressed; not on a header

#define NUM_DIGITAL_PINS 23
#define NUM_ANALOG_INPUTS 8

#define LED_BUILTIN PB3
#define USER_BTN PC13

#define PIN_SPI_SS PA10
#define PIN_SPI_SS1 PNUM_NOT_DEFINED
#define PIN_SPI_SS2 PNUM_NOT_DEFINED
#define PIN_SPI_SS3 PNUM_NOT_DEFINED
#define PIN_SPI_MOSI PB5
#define PIN_SPI_MISO PB4
#define PIN_SPI_SCK PB3

#define PIN_WIRE_SDA PB7
#define PIN_WIRE_SCL PA15

// Serial3 is D0/D1; Serial is the USB port. ALT1 picks USART3 over UART4.
#define SERIAL_UART_INSTANCE 3
#define PIN_SERIAL_RX (PC11 | ALT1)
#define PIN_SERIAL_TX (PC10 | ALT1)
#define PIN_SERIAL3_RX PIN_SERIAL_RX
#define PIN_SERIAL3_TX PIN_SERIAL_TX

#define TIMER_TONE TIM6
#define TIMER_SERVO TIM7

#define HAL_DAC_MODULE_ENABLED

#ifdef __cplusplus
#define SERIAL_PORT_MONITOR Serial
#define SERIAL_PORT_HARDWARE Serial3
#endif
