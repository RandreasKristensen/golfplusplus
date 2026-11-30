#include "net/online_config.h"

#include "game/json_util.h"

#include <algorithm>
#include <cstddef>
#include <utility>

std::optional<online_config> parse_online_config_from_text(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    if (!root || !root->is_object()) {
        return std::nullopt;
    }
    online_config config;
    const std::pair<const char*, std::string*> fields[] = {
        {"server_uri", &config.server_uri},
        {"database", &config.database},
        {"auth_issuer", &config.auth_issuer},
        {"auth_client_id", &config.auth_client_id},
        {"auth_scopes", &config.auth_scopes},
        {"auth_authorization_endpoint", &config.auth_authorization_endpoint},
        {"auth_token_endpoint", &config.auth_token_endpoint},
    };
    for (const auto& [key, field] : fields) {
        std::optional<std::string> value = json_string(*root, key);
        const bool may_be_empty = field == &config.auth_client_id;
        if (!value || (value->empty() && !may_be_empty)) {
            return std::nullopt;
        }
        *field = std::move(*value);
    }
    return config;
}

namespace {
std::string lowercase(std::string text) {
    for (char& character : text) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return text;
}

bool all_digits(const std::string& text) {
    return !text.empty() && text.find_first_not_of("0123456789") == std::string::npos;
}

// Scheme and host of a server URI, or nullopt when it is not well formed
// (no scheme, userinfo, empty or malformed host, bad port, control characters).
struct server_endpoint {
    std::string scheme;
    std::string host;
};

std::optional<server_endpoint> parse_server_endpoint(const std::string& uri) {
    const std::size_t scheme_end = uri.find("://");
    if (scheme_end == std::string::npos || scheme_end == 0) {
        return std::nullopt;
    }
    if (std::any_of(uri.begin(), uri.end(), [](const char c) { return static_cast<unsigned char>(c) <= ' ' || c == 0x7f; })) {
        return std::nullopt;
    }
    const std::size_t authority_start = scheme_end + 3U;
    const std::size_t authority_end = uri.find_first_of("/?#", authority_start);
    const std::string authority = uri.substr(authority_start, authority_end == std::string::npos ? std::string::npos
                                                                                                  : authority_end - authority_start);
    if (authority.find('@') != std::string::npos) {
        return std::nullopt;
    }
    std::string host;
    std::string port;
    bool has_port = false;
    std::string rest = authority;
    if (!authority.empty() && authority.front() == '[') {
        const std::size_t close = authority.find(']');
        if (close == std::string::npos) {
            return std::nullopt;
        }
        host = authority.substr(0, close + 1U);
        rest = authority.substr(close + 1U);
        if (!rest.empty() && rest.front() != ':') {
            return std::nullopt;
        }
    } else {
        const std::size_t colon = authority.find(':');
        host = authority.substr(0, colon);
        rest = colon == std::string::npos ? std::string() : authority.substr(colon);
        if (host.find_first_of("[]") != std::string::npos) {
            return std::nullopt;
        }
    }
    if (!rest.empty()) {
        has_port = true;
        port = rest.substr(1U);
    }
    if (host.empty() || host == "[]" || (has_port && (!all_digits(port) || port.size() > 5))) {
        return std::nullopt;
    }
    return server_endpoint{lowercase(uri.substr(0, scheme_end)), lowercase(host)};
}

// nullopt when the override may be used; otherwise why not.
std::optional<std::string> override_refusal(const std::string& server_uri) {
    const std::optional<server_endpoint> endpoint = parse_server_endpoint(server_uri);
    if (!endpoint) {
        return "the server address is not a valid URI with a host, without a user name or password";
    }
    const bool secure = endpoint->scheme == "https" || endpoint->scheme == "wss";
    const bool plain = endpoint->scheme == "http" || endpoint->scheme == "ws";
    const bool loopback = endpoint->host == "localhost" || endpoint->host == "127.0.0.1" || endpoint->host == "[::1]";
    if (secure || (plain && loopback)) {
        return std::nullopt;
    }
    if (plain) {
        return "plain http:// and ws:// are only allowed for this machine (localhost, 127.0.0.1, [::1]); use https:// or wss://";
    }
    return "the server address must start with https:// or wss://";
}
}

online_override_result with_overrides(online_config config,
                                      const std::string& server_uri,
                                      const std::string& database,
                                      const bool anonymous) {
    if (!server_uri.empty() && server_uri != config.server_uri) {
        if (const std::optional<std::string> refusal = override_refusal(server_uri)) {
            return {std::nullopt, "Online play is off: server override \"" + server_uri + "\" refused: " + *refusal +
                                      ". Put a server that needs plain http:// or sign-in in " + online_config_path + "."};
        }
        config.server_uri = server_uri;
        config.anonymous = true;
    } else {
        config.anonymous = anonymous;
    }
    if (!database.empty()) {
        config.database = database;
    }
    return {std::move(config), std::string()};
}
