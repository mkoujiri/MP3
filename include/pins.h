#ifndef PINS_H
#define PINS_H

// WM8960 pinout
#define I2S_BCLK_PIN        GPIO_NUM_4 // CLK
#define I2S_WS_PIN          GPIO_NUM_5
#define I2S_DOUT_PIN        GPIO_NUM_6 // TXSDA
// #define I2S_DIN_PIN         GPIO_NUM_7 // 
#define I2C_SDA_PIN         GPIO_NUM_8 // open pin?
#define I2C_SCL_PIN         GPIO_NUM_9
#define I2S_MCLK_PIN        I2S_GPIO_UNUSED

// SD card reader pinout
// #define SPI_CS      GPIO_NUM_10 // FSPICS0
// #define SPI_DI      GPIO_NUM_11 // FSPID
// #define SPI_CLK     GPIO_NUM_12 // FSPICLK
// #define SPI_DO      GPIO_NUM_13 // FSPIQ
#define PIN_CS0      GPIO_NUM_38 // FSPICS0
#define PIN_MOSI      GPIO_NUM_39 // FSPID
#define PIN_SCLK     GPIO_NUM_40 // FSPICLK
#define PIN_MISO      GPIO_NUM_41 // FSPIQ

// display
#define PIN_CS      GPIO_NUM_10 // FSPICS0
#define PIN_DIN     GPIO_NUM_11 // FSPID
#define PIN_CLK     GPIO_NUM_12 // FSPICLK
#define PIN_RST     GPIO_NUM_13 
#define PIN_BL      GPIO_NUM_14 
#define PIN_DC      GPIO_NUM_21 

#define PIN_SCROLL_UP    7
#define PIN_SCROLL_DOWN 15
#define PIN_SELECT      16
#define PIN_BACK        18

#define PIN_QUEUE       1

#define PIN_VOL_DOWN 47
#define PIN_VOL_UP   17

#include "driver/gpio.h"

#endif // PINS_H