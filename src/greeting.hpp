#pragma once

#include <string>
#include <string_view>

namespace my_url_shortener {

enum class UserType { kFirstTime, kKnown };

std::string SayHelloTo(std::string_view name, UserType type);

}  // namespace my_url_shortener