#pragma once

#include <string>
#include <string_view>
#include <vector>

std::string csv_escape(std::string_view field);
void write_csv_row(std::ostream& out, const std::vector<std::string>& fields);
