#include "parser.h"

bool DataParser::open(const std::string& filepath) {
    file.open(filepath, std::ios::binary);

    if (!file.is_open()) {
        return false;
    }

    formats.clear();
    return true;
}