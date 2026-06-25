#ifndef CAMERA_CONFIG_H
#define CAMERA_CONFIG_H

#include "esp_camera.h"

/*
 * FREENOVE ESP32-S3 WROOM N16R8 + OV2640
 * FPC 24-pin 排线座引脚映射
 * 确认日期: 2026-06-25
 */
static camera_config_t camera_config = {
    .pin_pwdn   = -1,     // PWDN  未接
    .pin_reset  = -1,     // RESET 未接
    .pin_xclk   = 15,     // XCLK  GPIO15
    .pin_sscb_sda = 4,    // SIOD  GPIO4  (I2C 数据)
    .pin_sscb_scl = 5,    // SIOC  GPIO5  (I2C 时钟)

    .pin_d7     = 16,     // Y9    GPIO16 (数据位7)
    .pin_d6     = 17,     // Y8    GPIO17 (数据位6)
    .pin_d5     = 18,     // Y7    GPIO18 (数据位5)
    .pin_d4     = 12,     // Y6    GPIO12 (数据位4)
    .pin_d3     = 10,     // Y5    GPIO10 (数据位3)
    .pin_d2     = 8,      // Y4    GPIO8  (数据位2)
    .pin_d1     = 9,      // Y3    GPIO9  (数据位1)
    .pin_d0     = 11,     // Y2    GPIO11 (数据位0)

    .pin_vsync  = 6,      // VSYNC GPIO6  (垂直同步)
    .pin_href   = 7,      // HREF  GPIO7  (水平参考)
    .pin_pclk   = 13,     // PCLK  GPIO13 (像素时钟)

    /* 输出格式：JPEG 直接出图，不进过 RGB 转换，省内存 */
    .xclk_freq_hz = 10000000,    // 从 20MHz 降到 10MHz，减小电流冲击
    .ledc_timer   = LEDC_TIMER_0,
    .ledc_channel = LEDC_CHANNEL_0,

    .pixel_format = PIXFORMAT_JPEG,
    .frame_size   = FRAMESIZE_SVGA,   // 800x600，够用
    .jpeg_quality = 12,               // 12 是质量，0-63，数值越小质量越好
    .fb_count     = 1,
    .fb_location  = CAMERA_FB_IN_PSRAM,
    .grab_mode    = CAMERA_GRAB_WHEN_EMPTY,
};

#endif /* CAMERA_CONFIG_H */
