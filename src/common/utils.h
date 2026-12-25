#pragma once

#include <string>
#include <vector>

namespace fract::common {

std::string trim(const std::string& s);
std::vector<std::string> split(const std::string& s, char delim);
std::string csv_escape(const std::string& s);
std::string iso8601_utc_now();
std::string get_hostname();
std::string get_git_commit();

} // namespace fract::common
