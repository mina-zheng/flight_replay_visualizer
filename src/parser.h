#include <cstdint>
#include <string>
#include <unordered_map>
#include <fstream>

struct LogMessage {
    uint64_t timestamp;
    std::string type;
    std::unordered_map<std::string, double> fields;
};

struct MessageFormat {
    uint8_t type;
    uint8_t length;
    std::string name;
    std::string format;
    std::string labels;
};

class DataParser {
    public:
        bool open(const std::string& filepath);

        bool readNext(LogMessage& message);

        void reset();
    
    private: 
        std::ifstream file;
        std::unordered_map<uint8_t, MessageFormat> formats;
};