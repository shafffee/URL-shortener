#pragma once

#include <userver/components/component.hpp>
#include <userver/server/handlers/http_handler_base.hpp>
#include <userver/storages/postgres/cluster.hpp>

namespace userver::components {
class Postgres;
}

namespace my_url_shortener {

// Class for working with DB
class UrlShortenerBase : public userver::server::handlers::HttpHandlerBase {
public:
    UrlShortenerBase(const userver::components::ComponentConfig& config,
                     const userver::components::ComponentContext& component_context);
    
    virtual ~UrlShortenerBase() = default;

protected:
    // Generate short url
    std::string GenerateShortCode() const;
    
    // Get original url using a short one
    std::optional<std::string> GetOriginalUrl(const std::string& short_code) const;
    
    // Save 
    std::string SaveUrl(const std::string& original_url) const;
    
    // Increase counter of clicks on url
    void IncrementClicks(const std::string& short_code) const;

    userver::storages::postgres::ClusterPtr pg_cluster_;
};

// Хендлер для создания коротких ссылок (POST /shorten)
class ShortenHandler final : public UrlShortenerBase {
public:
    static constexpr std::string_view kName = "handler-shorten";

    ShortenHandler(const userver::components::ComponentConfig& config,
                   const userver::components::ComponentContext& component_context)
        : UrlShortenerBase(config, component_context)
    {}

    std::string HandleRequestThrow(const userver::server::http::HttpRequest& request,
                                   userver::server::request::RequestContext&) const override;
};

// Handler for redirection (GET /{short_code})
class RedirectHandler final : public UrlShortenerBase {
public:
    static constexpr std::string_view kName = "handler-redirect";

    RedirectHandler(const userver::components::ComponentConfig& config,
                    const userver::components::ComponentContext& component_context)
        : UrlShortenerBase(config, component_context)
    {}

    std::string HandleRequestThrow(const userver::server::http::HttpRequest& request,
                                   userver::server::request::RequestContext&) const override;
};

}  // namespace my_url_shortener