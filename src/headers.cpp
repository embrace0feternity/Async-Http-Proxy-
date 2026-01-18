#include "headers.h"

#include <optional>
#include <ranges>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace std::string_view_literals;

using Callback = std::function<void(std::string_view, std::string_view)>;


void iterHeaders(std::string_view req, Callback&& callback) {
    /// Look for the first header. It must be the second line
    size_t pos = req.find("\r\n");
    if (pos == std::string_view::npos) {
        return; 
    }
    
    /// Skip \r\n before the first header
    pos += 2;
    
    while (pos < req.size()) {

        size_t line_end = req.find("\r\n", pos);
        
        /// The empty line between the list of headers and the body
        ///  or no headers at all. A request with NO headers is valid
        if (line_end == pos || line_end == std::string_view::npos) {
            break;
        }
        
        /// Get a header line
        std::string_view line = req.substr(pos, line_end - pos);
        
        /// Get header's name and value.
        size_t colon_pos = line.find(':');
        if (colon_pos != std::string_view::npos) {
            std::string_view name = line.substr(0, colon_pos);
            std::string_view value = line.substr(colon_pos + 1);
            
            while (!value.empty() && (value[0] == ' ' || value[0] == '\t')) {
                value.remove_prefix(1);
            }
            
            while (!value.empty() && (value[value.size() - 1] == ' ' || value[value.size() - 1] == '\t')) {
                value.remove_suffix(1);
            }
            
            callback(name, value);
        }

        pos = line_end + 2;
    }
}

///
///
///

std::pair<std::string_view, std::string_view> findHostPort(std::string_view req) {
    std::string_view hostValue = "\r\n";

    iterHeaders(req, [&](std::string_view name, std::string_view value) {
        if (name == "Host") {
            hostValue = value;
        }
    });
    
    if (hostValue == "\r\n") {
        throw std::invalid_argument("No \'Host\' header");
    }
    
    /// Look for the port
    std::size_t colon = hostValue.find(':');
    if (colon == std::string_view::npos) {
        /// 80 is a default port
        return make_pair(hostValue, "80");
    }
    
    auto host = hostValue.substr(0, colon);
    auto port = hostValue.substr(colon + 1);
    return make_pair(host, port);
}

///
///
///

std::optional<size_t> findContentLength(std::string_view req) {
    std::optional<std::size_t> length = {};

    iterHeaders(req, [&](std::string_view name, std::string_view value) {
        /// TODO make tolower
        if (name == "Content-Length") {
            length = std::stoull(std::string(value));
        }
    });

    return length;
}
