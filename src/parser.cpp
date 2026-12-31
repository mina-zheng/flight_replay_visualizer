#include "parser.h"
#include <vector>
#include <sstream>
#include <cstring>


constexpr FMT_TYPE = 128;

size_t sizeOf(char c) {
    switch (c) {
        case 'b': case 'B': case 'M': return 1;
        case 'h': case 'H': case 'c': case 'C': case 'g': return 2;
        case 'i': case 'I': case 'f': case 'e': case 'E': case 'L': case 'n': return 4;
        case 'd': case 'q': case 'Q': return 8;
        case 'N': return 16;
        case 'a': case 'Z': return 64;
        default: return 0;
    }
}

template <typename T>
double read(const char* p) {
    T value;
    std::memcpy(&value, p, sizeof(T));
    return static_cast<double>(value);
}
bool DataParser::open(const std::string& filepath) {
    file.open(filepath, std::ios::binary);

    if (!file.is_open()) {
        return false;
    }

    formats.clear();
    return true;
}

bool DataParser::readHelper(uint8_t& byte) {
    char val;

    if (!file.get(val)) {
        return false;
    }

    // defensive idiom - prevents sign extension of chars
    // with extended ASCII or raw binary data
    byte = static_cast<uint8_t>(
        static_cast<unsigned char>(val)
    );

    return true;
}

bool DataParser::findSync() {
    // Finds the two-byte sync 0xA3 0x95
    uint8_t first;
    uint8_t second;

    while (readHelper(first)) {
        if (first != 0xA3) {
            continue;
        }

        if (!readHelper(second)) {
            return false;
        }

        if (second == 0x95) {
            return true;
        }
        
        // Rewind cursor by 1 byte 
        if (second == 0xA3) {
            file.seekg(-1, std::ios::cur);
        }
    }

    return false;

}

bool DataParser::readNext(LogMessage& message) {
    if (!findSync()) {
        return false;
    }
    while (findSync()) {
        uint8_t type;

        if (!readHelper(type)) {
            return false;
        }

        if (type == FMT_TYPE) {
            if (!parseFormat()) return false;
            continue;
        }

        auto it = formats.find(type);
        if (it == formats.end()) continue;
        if (decode(it->second, message)) return true;

    }

    return false;    
}

bool DataParser::parseFormat() {
    MessageFormat format{};

    if (!readHelper(format.type)) {
        return false;
    }

    if (!readHelper(format.length)) {
        return false;
    }
    
    // Allocate for null terminator
    char name[5] = {};
    char formatString[17] = {};
    char labels[65] = {};

    file.read(name, 4);
    file.read(formatString, 16);
    file.read(labels, 64);

    if (!file) {
        return false;
    }

    format.name = name;
    format.format = formatString;
    format.labels = labels;

    formats[format.type] = format;

    return true;
}

bool DataParser::decode(const MessageFormat& format, LogMessage& message) {
    if (format.length < 3) return false;
    std::vector<char>payload(format.length - 3);
    if (!file.read(payload.data(), payload.size())) return false;

    message.type = format.name;
    message.timestamp = 0;
    message.fields.clear();

    std::istringstream labels(format.labels);
    std::string label;
    size_t offset = 0;

    for (char c : format.format) {
        const size_t size = sizeOf(c);
        if (size == 0 || offset + size > payload.size()) return false;
        std::getline(labels, label, ',');
        const char* p = payload.data() + offset;
        offset += size;

        double value;
        switch (c) {
            case 'b': value = read<int8_t>(p); break;
            case 'B': case 'M': value = read<uint8_t>(p); break;
            case 'h': value = read<int16_t>(p); break;
            case 'H': value = read<uint16_t>(p); break;
            case 'i': value = read<int32_t>(p); break;
            case 'I': value = read<uint32_t>(p); break;
            case 'f': value = read<float>(p); break;
            case 'd': value = read<double>(p); break;
            case 'q': value = read<int64_t>(p); break;
            case 'Q': value = read<uint64_t>(p); break;
            case 'c': value = read<int16_t>(p) * 0.01; break;
            case 'C': value = read<uint16_t>(p) * 0.01; break;
            case 'e': value = read<int32_t>(p) * 0.01; break;
            case 'E': value = read<uint32_t>(p) * 0.01; break;
            case 'L': value = read<int32_t>(p) * 1e-7; break;
            default: continue;  // text, arrays, half floats
        }
        message.fields[label] = value;
        if (label == "TimeUS") message.timestamp = static_cast<uint64_t>(value);

}

