#pragma once

#include <userver/components/component.hpp>
#include <userver/server/handlers/http_handler_base.hpp>
#include <userver/storages/postgres/cluster.hpp>

// Добавляем forward declaration для Postgres
namespace userver::components {
class Postgres;
}

namespace my_url_shortener {

// Базовый класс с общей логикой работы с БД
class UrlShortenerBase : public userver::server::handlers::HttpHandlerBase {
public:
    UrlShortenerBase(const userver::components::ComponentConfig& config,
                     const userver::components::ComponentContext& component_context);
    
    virtual ~UrlShortenerBase() = default;

protected:
    // Генерация короткого кода
    std::string GenerateShortCode() const;
    
    // Получение оригинальной ссылки по коду
    std::optional<std::string> GetOriginalUrl(const std::string& short_code) const;
    
    // Сохранение новой ссылки
    std::string SaveUrl(const std::string& original_url) const;
    
    // Увеличение счетчика переходов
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

// Хендлер для редиректа по коротким ссылкам (GET /{short_code})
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