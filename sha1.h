#pragma once

#include <vector>
#include <string>

std::vector<unsigned char> SHA1(const char *str, unsigned int len);
std::string base64_encode(const std::vector<unsigned char>& data);
