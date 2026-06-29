#pragma once

#include <functional>
#include <string>

struct WsClientConfig {
  std::string url;
  std::function<void()> on_open;
  std::function<void(const char*, size_t)> on_message;
  std::function<void(const std::string&)> on_error;
  std::function<void()> on_close;
};

class WsClient {
public:
  explicit WsClient(WsClientConfig cfg);
  ~WsClient();

  void run_for_seconds(int seconds);
  void stop();

private:
  struct Impl;
  Impl* impl_;
};
