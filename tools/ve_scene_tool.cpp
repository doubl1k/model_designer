#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "PrimitiveSerializer.h"
#include "Scene.h"
#include "SceneSerializer.h"

#ifndef VE_TOOL_VERSION
#define VE_TOOL_VERSION "unknown"
#endif

namespace {

constexpr int kExitOk = 0;
constexpr int kExitFailure = 1;
constexpr int kExitUsage = 2;

struct UsageError {
    std::string text;
};

void printHelp(std::FILE* out) {
    std::fputs(
        "ve_scene_tool " VE_TOOL_VERSION "\n"
        "\n"
        "Usage:\n"
        "  ve_scene_tool info    <file|->\n"
        "  ve_scene_tool convert <file|-> [--format json|csv]\n"
        "  ve_scene_tool --help | --version\n"
        "\n"
        "Input formats are detected automatically: json, csv, txt (single shape).\n"
        "Use '-' to read the scene from standard input.\n"
        "Result is written to standard output, errors to standard error.\n"
        "CSV output contains shapes only, scene settings are not stored in CSV.\n"
        "\n"
        "Environment:\n"
        "  VE_OUTPUT_FORMAT  json | csv   default output format of 'convert' (default: json)\n"
        "  VE_MAX_FILE_MB    1..1024      maximum input size in megabytes (default: 20)\n"
        "The --format option overrides VE_OUTPUT_FORMAT.\n"
        "\n"
        "Exit codes: 0 success, 1 input or processing error, 2 wrong usage or configuration.\n",
        out);
}

std::string envOr(const char* name, const std::string& fallback) {
    const char* value = std::getenv(name);
    return value && *value ? std::string(value) : fallback;
}

std::string parseOutputFormat(const std::string& value, const std::string& source) {
    if (value == "json" || value == "csv") return value;
    throw UsageError{source + " must be 'json' or 'csv', got '" + value + "'"};
}

long long parseMaxFileMb() {
    const std::string text = envOr("VE_MAX_FILE_MB", "20");
    char* end = nullptr;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != '\0' || value < 1 || value > 1024)
        throw UsageError{"VE_MAX_FILE_MB must be an integer from 1 to 1024, got '" + text + "'"};
    return value;
}

std::string readInput(const std::string& path, long long maxBytes) {
    std::ostringstream buffer;
    if (path == "-") {
        buffer << std::cin.rdbuf();
    } else {
        std::ifstream file(path, std::ios::binary);
        if (!file) throw std::runtime_error("cannot open file: " + path);
        buffer << file.rdbuf();
    }
    std::string content = buffer.str();
    if (static_cast<long long>(content.size()) > maxBytes)
        throw std::runtime_error("input is larger than VE_MAX_FILE_MB limit");
    if (content.empty()) throw std::runtime_error("input is empty");
    return content;
}

const char* formatName(SceneSerializer::FileFormat format) {
    switch (format) {
        case SceneSerializer::FileFormat::Json: return "json";
        case SceneSerializer::FileFormat::Csv: return "csv";
        case SceneSerializer::FileFormat::Txt: return "txt";
    }
    return "unknown";
}

int runInfo(const std::string& content) {
    const auto format = SceneSerializer::detectFormat(content);
    const SceneSerializer::SceneData data = SceneSerializer::fromAny(content);
    std::map<std::string, int> counts;
    for (const auto& item : data.items) ++counts[item->typeName()];
    std::printf("format: %s\n", formatName(format));
    std::printf("shapes: %zu\n", data.items.size());
    for (const auto& entry : counts) std::printf("  %s: %d\n", entry.first.c_str(), entry.second);
    return kExitOk;
}

int runConvert(const std::string& content, const std::string& outputFormat) {
    SceneSerializer::SceneData data = SceneSerializer::fromAny(content);
    Scene scene;
    scene.reset(std::move(data.items), data.settings);
    const std::string result = outputFormat == "csv" ? PrimitiveSerializer::toCsv(scene.items())
                                                      : SceneSerializer::toJson(scene);
    std::fwrite(result.data(), 1, result.size(), stdout);
    if (result.empty() || result.back() != '\n') std::fputc('\n', stdout);
    return kExitOk;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    try {
        if (args.empty()) {
            printHelp(stderr);
            return kExitUsage;
        }
        if (args[0] == "--help" || args[0] == "-h") {
            printHelp(stdout);
            return kExitOk;
        }
        if (args[0] == "--version") {
            std::printf("ve_scene_tool %s\n", VE_TOOL_VERSION);
            return kExitOk;
        }

        const std::string command = args[0];
        if (command != "info" && command != "convert") throw UsageError{"unknown command '" + command + "'"};

        std::string outputFormat = parseOutputFormat(envOr("VE_OUTPUT_FORMAT", "json"), "VE_OUTPUT_FORMAT");
        const long long maxBytes = parseMaxFileMb() * 1024 * 1024;

        std::string path;
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (args[i] == "--format") {
                if (i + 1 >= args.size()) throw UsageError{"--format needs a value"};
                outputFormat = parseOutputFormat(args[++i], "--format");
            } else if (path.empty()) {
                path = args[i];
            } else {
                throw UsageError{"unexpected argument '" + args[i] + "'"};
            }
        }
        if (path.empty()) throw UsageError{"file path is missing, use '-' for standard input"};

        const std::string content = readInput(path, maxBytes);
        return command == "info" ? runInfo(content) : runConvert(content, outputFormat);
    } catch (const UsageError& e) {
        std::fprintf(stderr, "error: %s\n\n", e.text.c_str());
        printHelp(stderr);
        return kExitUsage;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return kExitFailure;
    }
}
