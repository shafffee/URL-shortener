#include "static_handler.hpp"

#include <userver/server/handlers/http_handler_base.hpp>
#include <userver/components/component_config.hpp>
#include <userver/components/component_context.hpp>
#include <userver/utils/assert.hpp>
#include <fstream>
#include <sstream>

namespace my_url_shortener {

StaticPageHandler::StaticPageHandler(const userver::components::ComponentConfig& config,
    const userver::components::ComponentContext& context)
    : HttpHandlerBase(config, context) {
    
    // Загружаем HTML-страницу при старте
    std::ifstream file("/home/user/my_url_shortener/static/index.html");
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open /home/user/my_url_shortener/static/index.html");
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    html_content_ = buffer.str();
}

std::string StaticPageHandler::HandleRequestThrow(
    const userver::server::http::HttpRequest& request,
    userver::server::request::RequestContext&
) const{
    request.GetHttpResponse().SetContentType("text/html; charset=utf-8");
    return html_content_;
}

}  // namespace my_url_shortener