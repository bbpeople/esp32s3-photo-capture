/*
 * ESP32-S3 OV2640 拍照取景器
 * WiFi AP + MJPEG 推流 + 一键拍照下载
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_camera.h"
#include "camera_config.h"

static const char *TAG = "photo-cam";

#define WIFI_AP_SSID  "ESP32-CAM"
#define WIFI_AP_PASS  "12345678"

/* ========== WiFi AP ========== */

static void wifi_ap_init(void)
{
    ESP_LOGI(TAG, "[1/3] Init WiFi AP...");
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = WIFI_AP_SSID,
            .ssid_len = strlen(WIFI_AP_SSID),
            .password = WIFI_AP_PASS,
            .max_connection = 3,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK,
            .channel = 1,
        },
    };

    esp_wifi_set_mode(WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
    esp_wifi_start();

    ESP_LOGI(TAG, "[1/3] WiFi AP OK: SSID=%s", WIFI_AP_SSID);
}

/* ========== 摄像头 ========== */

static esp_err_t camera_init(void)
{
    ESP_LOGI(TAG, "[2/3] Init Camera...");
    esp_err_t err = esp_camera_init(&camera_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "[2/3] Camera init FAILED: 0x%x", err);
        return err;
    }
    /* 默认 QVGA 320x240 用于推流 */
    sensor_t *s = esp_camera_sensor_get();
    if (s) {
        s->set_framesize(s, FRAMESIZE_QVGA);
        s->set_quality(s, 12);
    }
    ESP_LOGI(TAG, "[2/3] Camera OK");
    return ESP_OK;
}

/* ========== HTTP: MJPEG 推流 ========== */

#define PART_BOUNDARY "123456789000000000000987654321"

static esp_err_t stream_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=" PART_BOUNDARY);

    while (true) {
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb) { continue; }

        char buf[128];
        int n = snprintf(buf, sizeof(buf),
            "\r\n--" PART_BOUNDARY "\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
            fb->len);

        if (httpd_resp_send_chunk(req, buf, n) != ESP_OK) break;
        if (httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len) != ESP_OK) break;
        esp_camera_fb_return(fb);
    }

    return ESP_FAIL;
}

/* ========== HTTP: 拍照 ========== */

static esp_err_t capture_handler(httpd_req_t *req)
{
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    esp_err_t res = httpd_resp_set_type(req, "image/jpeg");
    if (res == ESP_OK) {
        res = httpd_resp_send(req, (const char *)fb->buf, fb->len);
    }
    esp_camera_fb_return(fb);
    return res;
}

/* ========== HTTP: 网页 ========== */

static const char INDEX_HTML[] =
    "<!DOCTYPE html><html><head>"
    "<meta charset=\"utf-8\"/>"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"/>"
    "<title>ESP32-CAM</title>"
    "<style>"
    "body{background:#111;color:#fff;font-family:sans-serif;text-align:center;margin:0;padding:16px}"
    "img#stream{width:100%;max-width:640px;border:2px solid #444;border-radius:8px}"
    ".bar{display:flex;justify-content:center;gap:12px;margin:12px 0}"
    "button{padding:10px 28px;font-size:18px;border:none;border-radius:6px;cursor:pointer}"
    "button.c{background:#0a7;color:#fff}"
    "button.c:hover{background:#0c9}"
    "#cnt{font-size:20px;color:#aaa}"
    "#pre{max-width:160px;border:1px solid #555;border-radius:4px;margin:8px auto;display:none}"
    "</style></head><body>"
    "<h2>ESP32-S3 Camera</h2>"
    "<img id=\"stream\" src=\"/stream\" alt=\"\"/>"
    "<div class=\"bar\">"
    "<button class=\"c\" onclick=\"capture()\">Photo</button>"
    "<button onclick=\"document.getElementById('stream').src='/stream?'+Date.now()\">Reconnect</button>"
    "</div>"
    "<div id=\"cnt\">Taken: 0</div>"
    "<img id=\"pre\" alt=\"\"/>"
    "<script>"
    "let n=0;"
    "function capture(){"
    "var img=document.getElementById('stream');"
    "var url=img.src;img.src='';"
    "setTimeout(function(){fetch('/capture').then(function(r){return r.blob()}).then(function(b){"
    "n++;document.getElementById('cnt').textContent='Taken: '+n;"
    "var u=URL.createObjectURL(b);"
    "var p=document.getElementById('pre');p.src=u;p.style.display='block';"
    "var a=document.createElement('a');a.href=u;"
    "a.download=String(n).padStart(3,'0')+'.jpg';a.click()"
    "}).catch(function(e){}).finally(function(){img.src=url})},300)"
    "}"
    "</script></body></html>";

static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
    return ESP_OK;
}

/* ========== HTTP 服务器 ========== */

static void http_server_init(void)
{
    ESP_LOGI(TAG, "[3/3] Init HTTP server...");
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.lru_purge_enable = true;
    config.stack_size = 8192;
    config.max_open_sockets = 7;

    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "[3/3] HTTP server FAILED");
        return;
    }

    httpd_register_uri_handler(server, &(httpd_uri_t){
        .uri = "/", .method = HTTP_GET, .handler = index_handler });
    httpd_register_uri_handler(server, &(httpd_uri_t){
        .uri = "/stream", .method = HTTP_GET, .handler = stream_handler });
    httpd_register_uri_handler(server, &(httpd_uri_t){
        .uri = "/capture", .method = HTTP_GET, .handler = capture_handler });

    ESP_LOGI(TAG, "[3/3] HTTP OK: http://192.168.4.1");
}

/* ========== 入口 ========== */

void app_main(void)
{
    ESP_LOGI(TAG, "=== ESP32-CAM Starting ===");
    ESP_LOGI(TAG, "Free heap: %lu", (unsigned long)esp_get_free_heap_size());

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS: erasing and reinit...");
        nvs_flash_erase();
        ret = nvs_flash_init();
    }
    ESP_LOGI(TAG, "NVS init: %s", (ret == ESP_OK) ? "OK" : "FAIL");

    wifi_ap_init();
    camera_init();
    http_server_init();

    ESP_LOGI(TAG, "=== Ready! ===");
    ESP_LOGI(TAG, "Free heap: %lu", (unsigned long)esp_get_free_heap_size());
}
