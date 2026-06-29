#include "ws_client.hpp"

#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/beast/websocket/ssl.hpp>

#include <atomic>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace websocket = beast::websocket;
namespace ssl = asio::ssl;
using tcp = asio::ip::tcp;

namespace {
std::atomic<bool> g_stop_requested{false};

void on_signal(int) {
  g_stop_requested.store(true);
}
} // namespace

struct WsClient::Impl {
  WsClientConfig cfg;
  asio::io_context ioc;
  ssl::context ssl_ctx{ssl::context::tlsv12_client};
  std::unique_ptr<websocket::stream<beast::ssl_stream<beast::tcp_stream>>> ws;
  beast::flat_buffer buffer;

  explicit Impl(WsClientConfig c) : cfg(std::move(c)) {
    ssl_ctx.set_verify_mode(ssl::verify_peer);
#if defined(__APPLE__)
    const char* cert_paths[] = {
        "/opt/homebrew/etc/openssl@3/cert.pem",
        "/usr/local/etc/openssl@3/cert.pem",
        "/etc/ssl/cert.pem",
    };
    bool loaded = false;
    for (const char* path : cert_paths) {
      if (std::filesystem::exists(path)) {
        boost::system::error_code ec;
        ssl_ctx.load_verify_file(path, ec);
        if (!ec) {
          loaded = true;
          break;
        }
      }
    }
    if (!loaded) {
      ssl_ctx.set_default_verify_paths();
    }
#else
    ssl_ctx.set_default_verify_paths();
#endif
  }

  struct HostPath {
    std::string host;
    std::string port;
    std::string path;
  };

  static HostPath parse_url(const std::string& url) {
    constexpr std::string_view prefix = "wss://";
    if (url.rfind(prefix.data(), 0) != 0) {
      throw std::runtime_error("only wss:// supported");
    }
    const auto rest = url.substr(prefix.size());
    const auto slash = rest.find('/');
    const auto host_port = slash == std::string::npos ? rest : rest.substr(0, slash);
    const auto path = slash == std::string::npos ? "/" : rest.substr(slash);
    const auto colon = host_port.find(':');
    HostPath hp;
    if (colon == std::string::npos) {
      hp.host = host_port;
      hp.port = "443";
    } else {
      hp.host = host_port.substr(0, colon);
      hp.port = host_port.substr(colon + 1);
    }
    hp.path = std::string(path);
    return hp;
  }

  void connect() {
    const auto host_port = parse_url(cfg.url);
    tcp::resolver resolver(ioc);
    auto const results = resolver.resolve(host_port.host, host_port.port);

    beast::tcp_stream tcp_stream(ioc);
    tcp_stream.expires_after(std::chrono::seconds(30));
    tcp_stream.connect(results);
    tcp_stream.expires_never();

    ws = std::make_unique<websocket::stream<beast::ssl_stream<beast::tcp_stream>>>(
        std::move(tcp_stream), ssl_ctx);

    if (!SSL_set_tlsext_host_name(ws->next_layer().native_handle(), host_port.host.c_str())) {
      throw beast::system_error(
          beast::error_code(static_cast<int>(::ERR_get_error()), asio::error::get_ssl_category()),
          "SSL_set_tlsext_host_name");
    }

    ws->next_layer().handshake(ssl::stream_base::client);
    beast::get_lowest_layer(*ws).expires_never();
    ws->set_option(websocket::stream_base::timeout::suggested(beast::role_type::client));
    ws->handshake(host_port.host, host_port.path);
    beast::get_lowest_layer(*ws).expires_never();

    if (cfg.on_open) {
      cfg.on_open();
    }
  }

  void read_loop(int seconds) {
    const auto end = std::chrono::steady_clock::now() +
                     std::chrono::seconds(seconds > 0 ? seconds : 24 * 3600);

    while (!g_stop_requested.load()) {
      if (seconds > 0 && std::chrono::steady_clock::now() >= end) {
        break;
      }

      buffer.consume(buffer.size());
      beast::error_code ec;
      ws->read(buffer, ec);
      if (ec) {
        if (ec == websocket::error::closed) {
          if (cfg.on_close) {
            cfg.on_close();
          }
        } else if (cfg.on_error) {
          cfg.on_error(ec.message());
        }
        return;
      }

      const auto data = static_cast<const char*>(buffer.data().data());
      const auto len = buffer.data().size();
      if (cfg.on_message) {
        cfg.on_message(data, len);
      }
    }

    beast::error_code ec;
    ws->close(websocket::close_code::normal, ec);
    if (cfg.on_close) {
      cfg.on_close();
    }
  }
};

WsClient::WsClient(WsClientConfig cfg) : impl_(new Impl(std::move(cfg))) {}

WsClient::~WsClient() {
  delete impl_;
}

void WsClient::run_for_seconds(int seconds) {
  g_stop_requested.store(false);
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);

  try {
    impl_->connect();
    impl_->read_loop(seconds);
  } catch (const std::exception& ex) {
    if (impl_->cfg.on_error) {
      impl_->cfg.on_error(ex.what());
    }
  }
}

void WsClient::stop() {
  g_stop_requested.store(true);
}
