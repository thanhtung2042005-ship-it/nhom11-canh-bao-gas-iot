#ifndef WEB_HANDLER_H
#define WEB_HANDLER_H

#include <Arduino.h>
#include <WebServer.h>

// Khởi tạo Web Server và đăng ký các routes
bool initWebServer(WebServer &server);
void processWebControls();

// Cập nhật dữ liệu hiển thị cho Dashboard
void updateWebData(int gas, float temp, float humidity, bool flame,
                   bool valve, bool power, bool buzzer, bool fan,
                   const String &mode, const String &alertLevel,
                   const String &alertMsg);

#endif
