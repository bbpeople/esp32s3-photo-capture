# ESP32-S3 拍照取景器 - PC 端 Python 脚本
# 用法: python capture_viewfinder.py [ESP32_IP]
# 默认 IP: 192.168.4.1 (AP 模式)
# 按 空格键 拍照保存到 picture/ 目录
# 按 ESC 退出

import cv2
import os
import sys
from datetime import datetime

# 配置
DEFAULT_ESP_IP = "192.168.4.1"
SAVE_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "picture")

# 读取照片编号: 取已存在的最大编号 + 1
def get_next_number():
    os.makedirs(SAVE_DIR, exist_ok=True)
    nums = []
    for f in os.listdir(SAVE_DIR):
        if f.endswith(".jpg"):
            try:
                nums.append(int(os.path.splitext(f)[0]))
            except ValueError:
                pass
    return max(nums) + 1 if nums else 1

def main():
    esp_ip = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_ESP_IP
    stream_url = f"http://{esp_ip}/stream"
    capture_url = f"http://{esp_ip}/capture"

    print(f"连接 ESP32: {stream_url}")
    cap = cv2.VideoCapture(stream_url)
    if not cap.isOpened():
        print(f"无法连接到 {stream_url}")
        print("请确认: 1) 已连上 ESP32-CAM WiFi  2) 设备在线")
        input("按 Enter 退出...")
        return

    cv2.namedWindow("ESP32-CAM 取景器", cv2.WINDOW_NORMAL)
    cv2.resizeWindow("ESP32-CAM 取景器", 640, 480)

    photo_count = get_next_number()
    print(f"上次拍到第 {photo_count - 1} 张，从 {photo_count} 号开始")
    print("操作: 空格=拍照  ESC=退出")

    frame = None
    while True:
        ret, frame = cap.read()
        if not ret:
            print("断流重连...")
            cap.release()
            cap = cv2.VideoCapture(stream_url)
            continue

        # 叠加提示文字
        display = frame.copy()
        cv2.putText(display, f"已拍: {photo_count - 1} 张 | SPACE=拍照  ESC=退出",
                    (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 255, 0), 2)
        cv2.imshow("ESP32-CAM 取景器", display)

        key = cv2.waitKey(1) & 0xFF

        if key == 27:  # ESC
            break
        elif key == 32:  # SPACE
            # 保存当前帧
            filename = os.path.join(SAVE_DIR, f"{photo_count}.jpg")
            cv2.imwrite(filename, frame)
            print(f"已保存: {filename}")
            photo_count += 1

    cap.release()
    cv2.destroyAllWindows()
    print(f"拍照完成! 共保存 {photo_count - 1} 张到 {SAVE_DIR}")

if __name__ == "__main__":
    main()
