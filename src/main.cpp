#include "headers.h"

#include <boost/asio.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/read_until.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <stdexcept>
#include <string_view>
#include <iostream>
#include <print>

using boost::asio::io_service;
using boost::asio::co_spawn;
using boost::asio::async_read_until;
using boost::asio::awaitable;
using boost::asio::use_awaitable;
using boost::system::error_code;
using boost::asio::buffer;
using boost::asio::dynamic_buffer;
using boost::asio::transfer_at_least;
using boost::asio::detached;
using boost::asio::ip::tcp;


constexpr std::string_view delimiter = "\r\n\r\n";

namespace details {

  awaitable<tcp::socket> connectTo(std::string_view host, std::string_view port, io_service &io) {
      tcp::resolver resolver(io);
      auto endpoints = co_await resolver.async_resolve(host, port, use_awaitable);
      
      tcp::socket socket(io);
      co_await boost::asio::async_connect(socket, endpoints, use_awaitable);

      co_return std::move(socket);
  }

}

///
///
///

awaitable<void> session(tcp::socket clientSocket, io_service& io_service)
{
    boost::asio::streambuf buf;
    std::size_t bytesRead = co_await async_read_until(clientSocket, buf, delimiter, use_awaitable);
    
    std::string data;
    data.resize(bytesRead);
    buf.sgetn(data.data(), bytesRead);
    
    try {
      auto [targetHost, targetPort] = findHostPort(data);

      auto serverSocket = 
        co_await details::connectTo(targetHost, targetPort, io_service);
      
      /// Send a request to the server
      co_await async_write(serverSocket, boost::asio::buffer(targetHost), use_awaitable);
      
      /// Read the response. It may contain not only headers but also part of the body
      co_await async_read_until(serverSocket, buf, delimiter, use_awaitable);
      
      std::string response { boost::asio::buffers_begin(buf.data()),
          boost::asio::buffers_end(buf.data())};
      std::size_t readSize = buf.size();
      buf.consume(readSize);
      std::cout << "w0" << std::endl; 

      /// No \r\n\r\n found - error
      size_t headersEndPos = response.find(delimiter);
      if (headersEndPos == std::string::npos) {
          std::cout << "Invalid HTTP response" << std::endl;   
          throw std::runtime_error("Invalid HTTP response");
      }

      std::string headers = response.substr(0, headersEndPos + delimiter.size());
      std::cout << "Headers are \n" << headers << std::endl;      

      /// Send the headers to the client
      co_await async_write(clientSocket, boost::asio::buffer(headers), use_awaitable);

      /// Look for Content-Length amoung the headers. Content-Length absence
      ///  leads to error
      auto content_length = findContentLength(headers);
      if (content_length) {
        
        size_t body_remaining = content_length.value();
        
        /// Check if the part of the body was read with headers
        if (headers.size() < readSize) {
            std::string bodyPart = response.substr(headers.size());
            
            co_await async_write(clientSocket, boost::asio::buffer(bodyPart), use_awaitable);
            body_remaining -= bodyPart.size();
        }
        
        /// Read and write the remaining part
        if (body_remaining > 0) {
            std::string body;
            body.resize(body_remaining);
            std::size_t body_bytes = co_await async_read(serverSocket, 
                boost::asio::buffer(body), 
                use_awaitable);

            co_await async_write(
              clientSocket, 
              boost::asio::buffer(body.data(), body_bytes), 
              use_awaitable
            );
        }
        
        std::cout << "Total transferred: " << content_length.value() + headers.size() 
          << " bytes" << std::endl;
      }
      else {
        std::string err {"No \'Content-Length\' header"};
        co_await async_write(
              clientSocket, 
              boost::asio::buffer(err.data(), err.size()), 
              use_awaitable
            );
      }

    }
    catch (const std::exception &e) {
      std::cerr << "EXCEPTION " << e.what() << "\n\n";
    }
}

///
///
///

class Server
{
public:
  Server(io_service& io_service, short port)
    : io_service_(io_service)
    , acceptor_(io_service, tcp::endpoint(tcp::v4(), port))
    , socket_(io_service)
  {
    do_accept();
  }

private:
  void do_accept()
  {
    acceptor_.async_accept(socket_,
      [this](error_code ec)
      {
        if (ec)
        {
            std::println(std::cerr, "Error: {}", ec.message());
            return;
        }

        tcp::socket client = std::move(socket_);
        co_spawn(io_service_, 
                session(std::move(client), io_service_), 
                detached);
        
        socket_ = tcp::socket(io_service_);

        do_accept();
      }
    );
  }

  io_service& io_service_;
  tcp::acceptor acceptor_;
  tcp::socket socket_;
};

///
///
///

int main(int argc, char* argv[]) {
    if (argc != 2) {
      std::cerr << "Usage: proxy_server";
      std::cerr << " <listen_port>\n";
      return 1;
    }
    io_service io_service(1);
    Server server(io_service, std::atoi(argv[1]));
    io_service.run();
    return 0;
}