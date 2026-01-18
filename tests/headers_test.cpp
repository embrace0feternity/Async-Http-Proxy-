#include <gtest/gtest.h>
#include <stdexcept>
#include <string_view>
#include "headers.h"

///
///
///

TEST(iterHeaders, Empty) {
  std::string_view empty = "";
  std::unordered_map<std::string_view, std::string_view> headers {};

  iterHeaders(empty, [&headers](std::string_view name, std::string_view value){
    headers.emplace(name, value);
  });

  EXPECT_TRUE(headers.empty());
}

///
///
///

TEST(iterHeaders, SkipRequestLine) {
  std::string_view request = "GET / HTTP/1.1\r\n"
        "myHeader: mheader"
        "\r\n";
  std::unordered_map<std::string_view, std::string_view> headers {};

  iterHeaders(request, [&headers](std::string_view name, std::string_view value){
    headers.emplace(name, value);
  });

  EXPECT_FALSE(headers.empty());
  EXPECT_EQ(1, headers.size());
  EXPECT_EQ("mheader", headers["myHeader"]);
}

///
///
///

TEST(iterHeaders, SingleHeader) {
  /// Incorrect host name
  std::string request = "POST /api/data HTTP/1.1\r\n"
                          "Authorization: user\r\n"
                          "\r\n"
                          "bodyname: bodyvalue";
                          std::unordered_map<std::string_view, std::string_view> headers {};

  iterHeaders(request, [&headers](std::string_view name, std::string_view value){
    headers.emplace(name, value);
  });

  EXPECT_FALSE(headers.empty());
  EXPECT_EQ(1, headers.size());
  EXPECT_EQ("user", headers["Authorization"]);
}

///
///
///

TEST(iterHeaders, MultipleHeaders) {
  std::string request = "POST /api/data HTTP/1.1\r\n"
                          "Host: example.com\r\n"
                          "Content-Type: app\r\n"
                          "Content-ID-Type: 42\r\n"
                          "Authorization: user\r\n"
                          "\r\n"
                          "bodyname: bodyvalue";
                          std::unordered_map<std::string_view, std::string_view> headers {};

  iterHeaders(request, [&headers](std::string_view name, std::string_view value){
    headers.emplace(name, value);
  });

  EXPECT_FALSE(headers.empty());
  EXPECT_EQ(4, headers.size());
  EXPECT_EQ("example.com", headers["Host"]);
  EXPECT_EQ("user", headers["Authorization"]);
}

///
///
///

TEST(iterHeaders, MultipleSameHeaders) {
  std::string request = "POST /api/data HTTP/1.1\r\n"
                          "Host: super_ai.com\r\n"
                          "Host: bad_ai.com\r\n"
                          "User: dev\r\n"
                          "User: super\r\n"
                          "User: _\r\n"
                          "\r\n";
  std::unordered_map<std::string_view, std::size_t> headers {};

  int sameHeaderCounter = 0;
  iterHeaders(request, [&headers, sameHeaderCounter]
    (std::string_view name, std::string_view value){
      headers[name] += 1;
  });

  EXPECT_FALSE(headers.empty());
  EXPECT_EQ(2, headers.size());
  EXPECT_EQ(2, headers["Host"]);
  EXPECT_EQ(3, headers["User"]);
}

///
///
///

TEST(findHostPort, Simple) {
  std::string request = "HTTP/1.1\r\n"
                          "Host: local:85\r\n"
                          "\r\n"
                          "bodyname: bodyvalue";
  
  std::string_view host;
  std::string_view port;

  auto f = [&]{
    auto [h, v] = findHostPort(request);
    host = h;
    port = v;
  };

  EXPECT_NO_THROW(f());
  
  EXPECT_EQ("local", host);
  EXPECT_EQ("85", port);
}

///
///
///


TEST(findHostPort, SeveralRepetitiveHosts) {
  std::string request = "HTTP/1.1\r\n"
                          "Hoooooost: __\r\n"
                          "Host: remote:84\r\n"
                          "Host: local:85\r\n"
                          "\r\n"
                          "bodyname: bodyvalue";
  
  std::string_view host;
  std::string_view port;

  auto f = [&]{
    auto [h, v] = findHostPort(request);
    host = h;
    port = v;
  };

  EXPECT_NO_THROW(f());
  
  EXPECT_EQ("local", host);
  EXPECT_EQ("85", port);
}

///
///
///

TEST(findHostPort, DefaultPort) {
  std::string request = "HTTP/1.1\r\n"
                          "Host: local\r\n"
                          "\r\n"
                          "bodyname: bodyvalue";
  
  std::string_view host;
  std::string_view port;

  auto f = [&]{
    auto [h, v] = findHostPort(request);
    host = h;
    port = v;
  };

  EXPECT_NO_THROW(f());
  
  EXPECT_EQ("local", host);
  EXPECT_EQ("80", port);
}

///
///
///

TEST(findHostPort, NoHost) {
  std::string request = "HTTP/1.1\r\n"
                          "\r\n"
                          "bodyname: bodyvalue";

  EXPECT_THROW(findHostPort(request), std::invalid_argument);

  request = "HTTP/1.1\r\n"
            "\r\n"
            "bodyname: bodyvalue"
            "Host: local\r\n";

  EXPECT_THROW(findHostPort(request), std::invalid_argument);
}

///
///
///

TEST(findContentLength, Simple) {
  std::string response = "HTTP/1.1 200 OK\r\n"
                          "Content-Type: text/html\r\n"
                          "Content-Length: 4096\r\n"
                          "\r\n";

  auto length = findContentLength(response);
  EXPECT_EQ(length.value(), 4096);
}

///
///
///

TEST(findContentLength, NoContentLength) {
  std::string response = "HTTP/1.1 200 OK\r\n"
                              "Content-Type: text/html\r\n"
                              "Content----Length: 2048\r\n"
                              "\r\n";

  auto length = findContentLength(response);
  EXPECT_FALSE(length);

  response = "HTTP/1.1 200 OK\r\n"
              "Content-Type: text/html\r\n"
              "\r\n"
              "Content-Length: 2048\r\n"
              "\r\n";

  length = findContentLength(response);
  EXPECT_FALSE(length);
}
