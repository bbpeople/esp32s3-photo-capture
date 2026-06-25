/*
 * ESP32-S3 OV2640 拍照取景器
 *
 * 功能: WiFi AP 模式，MJPEG 推流 + 拍照回传
 * 连接: 连上 ESP32-CAM WiFi，浏览器或 Python 脚本访问
 * 引脚: FREENOVE ESP32-S3 WROOM N16R8 + OV2640 FPC 排线座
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
#include "camera_config.h"

static const char *TAG = "photo-cam";

/* ========== WiFi AP 配置 ========== */

#define WIFI_AP_SSID     "ESP32-CAM"
#define WIFI_AP_PASS     "12345678"
#define WIFI_AP_CHANNEL  1
#define MAX_STA_CONN     3

static void wifi_ap_init(void)
{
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
            .max_connection = MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK,
            .channel = WIFI_AP_CHANNEL,
        },
    };

    esp_wifi_set_mode(WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
    esp_wifi_start();

    ESP_LOGI(TAG, "WiFi AP started: SSID=%s, IP=192.168.4.1", WIFI_AP_SSID);
}

/* ========== 摄像头初始化 ========== */

static esp_err_t camera_init(void)
{
    esp_err_t err = esp_camera_init(&camera_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Camera init failed: 0x%x", err);
        return err;
    }

    sensor_t *s = esp_camera_sensor_get();
    s->set_framesize(s, FRAMESIZE_QVGA);    // 320x240，流用小分辨率
    s->set_quality(s, 12);

    ESP_LOGI(TAG, "Camera initialized OK");
    return ESP_OK;
}

/* ========== HTTP 服务: MJPEG 推流 ========== */

#define PART_BOUNDARY "123456789000000000000987654321"
static const char *_STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char *_STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char *_STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static esp_err_t stream_handler(httpd_req_t *req)
{
    esp_err_t res = ESP_OK;

    res = httpd_resp_set_type(req, _STREAM_CONTENT_TYPE);
    if (res != ESP_OK) return res;

    while (true) {
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb) {
            ESP_LOGE(TAG, "Camera capture failed in stream");
            res = ESP_FAIL;
            break;
        }

        /* 写入 boundary 分隔符 */
        res = httpd_resp_send_chunk(req, _STREAM_BOUNDARY, strlen(_STREAM_BOUNDARY));
        if (res != ESP_OK) break;

        /* 写入 Content-Type + Content-Length 头 */
        char hdr[64];
        int hdr_len = snprintf(hdr, sizeof(hdr), _STREAM_PART, fb->len);
        res = httpd_resp_send_chunk(req, hdr, hdr_len);
        if (res != ESP_OK) break;

        /* 写入 JPEG 数据 */
        res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
        esp_camera_fb_return(fb);
        if (res != ESP_OK) break;
    }

    return res;
}

/* ========== HTTP 服务: 拍照下载 ========== */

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

/* ========== HTTP 服务: 网页 ========== */

static const char *INDEX_HTML =
    "<!DOCTYPE html><html><head>"
    "<meta charset=\"utf-8\"/>"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"/>"
    "<title>ESP32-CAM 拍照取景器</title>"
    "<style>"
    "body{background:#111;color:#fff;font-family:sans-serif;text-align:center;margin:0;padding:16px}"
    "video{width:100%;max-width:640px;border:2px solid #444;border-radius:8px;background:#000}"
    ".bar{display:flex;justify-content:center;gap:12px;margin:12px 0;flex-wrap:wrap}"
    "button{padding:10px 28px;font-size:18px;border:none;border-radius:6px;cursor:pointer}"
    "button.capture{background:#0a7;color:#fff}"
    "button.capture:hover{background:#0c9}"
    "#count{font-size:20px;color:#aaa;margin:8px 0}"
    "#preview{max-width:160px;border:1px solid #555;border-radius:4px;margin:8px auto;display:none}"
    "</style></head><body>"
    "<h2>ESP32-S3 取景器</h2>"
    "<img id=\"stream\" src=\"/stream\" alt=\"实时画面\"/>"
    "<div class=\"bar\">"
    "<button class=\"capture\" onclick=\"capture()\">拍照</button>"
    "<button onclick=\"toggleStream()\">暂停/继续</button>"
    "</div>"
    "<div id=\"count\">已拍: 0 张</div>"
    "<img id=\"preview\" alt=\"上一张\"/>"
    "<script>"
    "let count=0;"
    "function capture(){"
    "fetch('/capture').then(r=>r.blob()).then(b=>{"
    "count++;document.getElementById('count').textContent='已拍: '+count+' 张';"
    "let url=URL.createObjectURL(b);"
    "let p=document.getElementById('preview');p.src=url;p.style.display='block';"
    "let a=document.createElement('a');a.href=url;"
    "let s=String(count).padStart(3,'0');a.download=s+'.jpg';a.click()"
    "})}"
    "let streaming=true;"
    "function toggleStream(){"
    "let s=document.getElementById('stream');"
    "if(streaming){s.src='';streaming=false}"
    "else{s.src='/stream?'+Date.now();streaming=true}"
    "}"
    "</script></body></html>";

static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
    return ESP_OK;
}

/* ========== HTTP 服务启动 ========== */

static void http_server_init(void)
{
    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.lru_purge_enable = true;

    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "HTTP server start failed");
        return;
    }

    httpd_uri_t uri_index = {
        .uri       = "/",
        .method    = HTTP_GET,
        .handler   = index_handler,
    };
    httpd_register_uri_handler(server, &uri_index);

    httpd_uri_t uri_stream = {
        .uri       = "/stream",
        .method    = HTTP_GET,
        .handler   = stream_handler,
    };
    httpd_register_uri_handler(server, &uri_stream);

    httpd_uri_t uri_capture = {
        .uri       = "/capture",
        .method    = HTTP_GET,
        .handler   = capture_handler,
    };
    httpd_register_uri_handler(server, &uri_capture);

    ESP_LOGI(TAG, "HTTP server started: http://192.168.4.1");
}

/* ========== 入口 ========== */

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S3 Photo Capture starting...");

    nvs_flash_init();
    wifi_ap_init();
    camera_init();
    http_server_init();

    ESP_LOGI(TAG, "Ready! Connect to WiFi [%s] and open http://192.168.4.1", WIFI_AP_SSID);
}
