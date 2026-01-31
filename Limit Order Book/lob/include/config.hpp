#ifndef LOB_CONFIG_HPP
#define LOB_CONFIG_HPP

#include <cstddef>
#include <string>

namespace lob {

// Engine configuration (e.g. snapshot depth).
struct EngineConfig {
    std::size_t max_l2_levels{10};
};

// Server configuration (host, port, static file root).
struct ServerConfig {
    std::string host{"0.0.0.0"};
    int port{8080};
    std::string frontend_dir{"frontend"};
};

}  // namespace lob

#endif
