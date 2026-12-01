#pragma once

#include <string>
#include <vector>

#include "Message.h"
#include "Requests.h"

namespace PrimitiveSerializer {

class SerializerError : public LocalizedError {
public:
    using LocalizedError::LocalizedError;
};

std::string toText(const Request& request);
RequestPtr fromText(const std::string& content);

std::string toCsv(const std::vector<RequestPtr>& requests);
std::vector<RequestPtr> fromCsv(const std::string& content);

std::string formatFloat(float value);
float parseFloat(const std::string& text);
int parseInt(const std::string& text);

}  // namespace PrimitiveSerializer
