#pragma once

#include <cstddef>
#include <string_view>

namespace archetra::scene::detail {

inline constexpr std::size_t max_objects = 10'000;
void check_name(std::string_view name);
void check_mesh(std::string_view key);

} // namespace archetra::scene::detail
