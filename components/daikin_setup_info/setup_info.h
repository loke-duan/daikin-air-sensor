#pragma once
#include "esphome/core/component.h"
#include "esphome/core/application.h"
#include "esphome/components/captive_portal/captive_portal.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/components/wifi/wifi_component.h"
#include <lwip/sockets.h>

namespace esphome::daikin_setup_info {

class SetupInfo : public Component, public AsyncWebHandler {
 public:
  void set_page(const uint8_t *page, size_t size) { page_ = page; size_ = size; }
  void set_script_hash(const char *value) { script_hash_ = value; }
  float get_setup_priority() const override { return setup_priority::WIFI + 2.0f; }
  void setup() override {
    // Register before the native portal's catch-all, without starting a server.
    web_server_base::global_web_server_base->add_handler_without_auth(this);
  }
  bool canHandle(AsyncWebServerRequest *request) const override {
    if (!captive_portal::global_captive_portal->is_active() || request->method() != HTTP_GET)
      return false;
    char buffer[AsyncWebServerRequest::URL_BUF_SIZE];
    auto url = request->url_to(buffer);
    // Serve the same single page at /wifi-setup and OS captive portal probe URLs.
    return url != "/config.json" && url != "/wifisave" && url != "/update";
  }
  void handleRequest(AsyncWebServerRequest *request) override {
    // The shared native listener also binds STA while fallback AP is open.
    // Only disclose the key through the AP interface, never through the LAN IP.
    sockaddr_in address{};
    socklen_t length = sizeof(address);
    char ip[INET_ADDRSTRLEN];
    char ap_buffer[network::IP_ADDRESS_BUFFER_SIZE];
    const std::string ap_ip = wifi::global_wifi_component->wifi_soft_ap_ip().str_to(ap_buffer);
    httpd_req_t *raw = *request;
    if (getsockname(httpd_req_to_sockfd(raw), reinterpret_cast<sockaddr *>(&address), &length) != 0 ||
        address.sin_family != AF_INET ||
        inet_ntop(AF_INET, &address.sin_addr, ip, sizeof(ip)) == nullptr || ap_ip != ip) {
      request->send(403, "text/plain", "Connect to the device setup hotspot to view HA credentials.");
      return;
    }
    auto *response = request->beginResponse(200, "text/html; charset=utf-8", page_, size_);
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "no-store");
    // Override WebServerBase's default wildcard CORS header for this secret page.
    const auto origin = "http://" + ap_ip;
    response->addHeader("Access-Control-Allow-Origin", origin.c_str());
    response->addHeader("Cross-Origin-Resource-Policy", "same-origin");
    response->addHeader("X-Frame-Options", "DENY");
    response->addHeader("Referrer-Policy", "no-referrer");
    response->addHeader("X-Content-Type-Options", "nosniff");
    const std::string policy = std::string("default-src 'none'; style-src 'unsafe-inline'; img-src data:; ") +
        "script-src 'sha256-" + script_hash_ + "'; connect-src 'self'; " +
        "frame-ancestors 'none'; base-uri 'none'; form-action 'self'";
    response->addHeader("Content-Security-Policy", policy.c_str());
    request->send(response);
  }
 protected:
  const uint8_t *page_{nullptr};
  size_t size_{0};
  const char *script_hash_{nullptr};
};

}  // namespace esphome::daikin_setup_info
