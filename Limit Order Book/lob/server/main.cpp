// C++ HTTP server for the limit order book: REST API + static frontend.
// Build with: link lob + httplib (see CMake option LOB_BUILD_SERVER).
// Entry point: parses config, wires engine + JSON API, registers routes.

#include "config.hpp"
#include "json_api.hpp"
#include "matching_engine.hpp"
#include "types.hpp"
#include <httplib.h>
#include <string>

namespace {

void set_cors(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
}

}  // namespace

int main(int argc, char** argv) {
    lob::ServerConfig srv_cfg;
    if (argc >= 2) srv_cfg.port = std::atoi(argv[1]);
    if (argc >= 3) srv_cfg.host = argv[2];
    if (argc >= 4) srv_cfg.frontend_dir = argv[3];

    lob::EngineConfig eng_cfg;
    lob::MatchingEngine engine(eng_cfg);
    httplib::Server svr;

    svr.set_default_headers({{"Content-Type", "application/json"}});

    using namespace lob::json;

    svr.Get("/api/book", [&engine](const httplib::Request&, httplib::Response& res) {
        set_cors(res);
        res.set_content(to_json(engine.snapshot()), "application/json");
    });

    svr.Get("/api/spread", [&engine](const httplib::Request&, httplib::Response& res) {
        set_cors(res);
        auto sp = engine.spread();
        if (sp) res.set_content("{\"spread\":" + std::to_string(*sp) + "}", "application/json");
        else res.set_content("{\"spread\":null}", "application/json");
    });

    svr.Get("/api/mid", [&engine](const httplib::Request&, httplib::Response& res) {
        set_cors(res);
        auto mid = engine.mid_price();
        if (mid) res.set_content("{\"mid\":" + std::to_string(*mid) + "}", "application/json");
        else res.set_content("{\"mid\":null}", "application/json");
    });

    svr.Get("/api/trades", [&engine](const httplib::Request&, httplib::Response& res) {
        set_cors(res);
        res.set_content(to_json_trades(engine.trades()), "application/json");
    });

    svr.Get("/api/orders", [&engine](const httplib::Request& req, httplib::Response& res) {
        set_cors(res);
        bool open_only = (req.get_param_value("open") == "1" || req.get_param_value("open") == "true");
        auto orders = open_only ? engine.open_orders() : engine.all_orders();
        res.set_content(to_json_orders(orders), "application/json");
    });

    svr.Get("/api/position", [&engine](const httplib::Request&, httplib::Response& res) {
        set_cors(res);
        res.set_content(to_json_position(engine.position()), "application/json");
    });

    svr.Post("/api/order", [&engine](const httplib::Request& req, httplib::Response& res) {
        set_cors(res);
        auto opt = parse_order_request(req.body);
        if (!opt) {
            res.set_content("{\"accepted\":false,\"reject_reason\":\"invalid request body\"}", "application/json");
            return;
        }
        auto r = engine.submit(opt->side, opt->type, opt->price, opt->qty);
        res.set_content(to_json(r), "application/json");
    });

    svr.Post("/api/cancel", [&engine](const httplib::Request& req, httplib::Response& res) {
        set_cors(res);
        auto id = parse_cancel_request(req.body);
        bool ok = id && engine.cancel(*id);
        res.set_content("{\"ok\":" + std::string(ok ? "true" : "false") + "}", "application/json");
    });

    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        set_cors(res);
        res.status = 204;
    });

    svr.set_base_dir(srv_cfg.frontend_dir.c_str());

    std::printf("LOB server: http://%s:%d\n", srv_cfg.host.c_str(), srv_cfg.port);
    std::printf("API: GET /api/book, /api/spread, /api/mid, /api/trades, /api/orders?open=1, /api/position | POST /api/order, /api/cancel\n");
    std::printf("Open http://localhost:%d in a browser for the UI.\n", srv_cfg.port);
    svr.listen(srv_cfg.host.c_str(), srv_cfg.port);
    return 0;
}
