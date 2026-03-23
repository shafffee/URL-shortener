#include <url_shortener_handler.hpp>

#include <random>
#include <string>
#include <optional>

#include <userver/storages/postgres/component.hpp>  // Важно: включаем полное определение Postgres
#include <userver/storages/postgres/component.hpp>  // Этот заголовок содержит полное определение
#include <userver/utils/assert.hpp>

namespace my_url_shortener {

namespace {
    const std::string kChars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const int kShortCodeLength = 6;
}

// Реализация конструктора базового класса
UrlShortenerBase::UrlShortenerBase(
    const userver::components::ComponentConfig& config,
    const userver::components::ComponentContext& component_context)
    : HttpHandlerBase(config, component_context),
      pg_cluster_(component_context.FindComponent<userver::components::Postgres>("postgres-db-1").GetCluster())
{}

std::string UrlShortenerBase::GenerateShortCode() const {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, kChars.size() - 1);
    
    std::string short_code;
    short_code.reserve(kShortCodeLength);
    
    for (int i = 0; i < kShortCodeLength; ++i) {
        short_code += kChars[dis(gen)];
    }
    
    return short_code;
}

std::optional<std::string> UrlShortenerBase::GetOriginalUrl(const std::string& short_code) const {
    auto result = pg_cluster_->Execute(
        userver::storages::postgres::ClusterHostType::kSlave,
        "SELECT original_url FROM url_shortener.urls WHERE short_code = $1",
        short_code
    );
    
    if (result.IsEmpty()) {
        return std::nullopt;
    }
    
    return result.AsSingleRow<std::string>();
}

void UrlShortenerBase::IncrementClicks(const std::string& short_code) const {
    pg_cluster_->Execute(
        userver::storages::postgres::ClusterHostType::kMaster,
        "UPDATE url_shortener.urls SET clicks_count = clicks_count + 1 WHERE short_code = $1",
        short_code
    );
}

std::string UrlShortenerBase::SaveUrl(const std::string& original_url) const {
    // Проверить, сгенерирована ли уже такая ссылка
    auto existing = pg_cluster_->Execute(
        userver::storages::postgres::ClusterHostType::kSlave,
        "SELECT short_code FROM url_shortener.urls WHERE original_url = $1",
        original_url
    );
    
    if (!existing.IsEmpty()) {
        return existing.AsSingleRow<std::string>();
    }
    
    // Если не сгенерирована - сделать короткую
    std::string short_code;
    bool unique = false;
    
    while (!unique) {
        short_code = GenerateShortCode();
        auto result = pg_cluster_->Execute(
            userver::storages::postgres::ClusterHostType::kMaster,
            "INSERT INTO url_shortener.urls(short_code, original_url) VALUES($1, $2) "
            "ON CONFLICT (short_code) DO NOTHING "
            "RETURNING short_code",
            short_code, original_url
        );
        
        if (!result.IsEmpty()) {
            unique = true;
        }
    }
    
    return short_code;
}

// Хендлер для создания коротких ссылок
std::string ShortenHandler::HandleRequestThrow(
    const userver::server::http::HttpRequest& request,
    userver::server::request::RequestContext&) const {
    
    auto& response = request.GetHttpResponse();
    
    // Проверяем метод
    if (request.GetMethod() != userver::server::http::HttpMethod::kPost) {
        response.SetStatus(userver::server::http::HttpStatus::kMethodNotAllowed);
        return R"({"error": "Method not allowed. Use POST."})";
    }
    
    const auto& original_url = request.GetArg("url");
    
    if (original_url.empty()) {
        response.SetStatus(userver::server::http::HttpStatus::kBadRequest);
        return R"({"error": "URL parameter is required"})";
    }
    
    // Простая валидация URL
    if (original_url.find("http://") != 0 && original_url.find("https://") != 0) {
        response.SetStatus(userver::server::http::HttpStatus::kBadRequest);
        return R"({"error": "Invalid URL format. URL must start with http:// or https://"})";
    }
    
    auto short_code = SaveUrl(original_url);
    response.SetStatus(userver::server::http::HttpStatus::kCreated);
    
    return "{\"short_url\": \"/" + short_code + "\"}";
}

// Хендлер для редиректа
std::string RedirectHandler::HandleRequestThrow(
    const userver::server::http::HttpRequest& request,
    userver::server::request::RequestContext&) const {
    
    auto& response = request.GetHttpResponse();
    
    // Проверяем метод
    if (request.GetMethod() != userver::server::http::HttpMethod::kGet) {
        response.SetStatus(userver::server::http::HttpStatus::kMethodNotAllowed);
        return R"({"error": "Method not allowed. Use GET."})";
    }
    
    const auto path = request.GetRequestPath();
    
    // Убираем первый слеш, получаем короткий код
    if (path.size() <= 1) {
        response.SetStatus(userver::server::http::HttpStatus::kNotFound);
        return R"({"error": "Short URL not found"})";
    }
    
    std::string short_code = path.substr(1);
    
    auto original_url = GetOriginalUrl(short_code);
    if (!original_url.has_value()) {
        response.SetStatus(userver::server::http::HttpStatus::kNotFound);
        return R"({"error": "Short URL not found"})";
    }
    
    IncrementClicks(short_code);
    response.SetStatus(userver::server::http::HttpStatus::kMovedPermanently);
    response.SetHeader(std::string("Location"), *original_url);
    return "";
}

}  // namespace my_url_shortener