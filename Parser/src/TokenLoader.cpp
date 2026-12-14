#include "TokenLoader.h"

#include <fstream>
#include <sstream>

namespace {

std::string trimCopy(const std::string& text) {
    const char* whitespace = " \t\r\n";
    const size_t begin = text.find_first_not_of(whitespace);
    if (begin == std::string::npos) {
        return std::string();
    }
    const size_t end = text.find_last_not_of(whitespace);
    return text.substr(begin, end - begin + 1);
}

TokenLoadResult fail(int line, const std::string& message) {
    TokenLoadResult result;
    result.success = false;
    result.errorLine = line;
    result.errorMessage = message;
    return result;
}

}

TokenLoadResult loadTokensFromText(const std::string& text) {
    TokenLoadResult result;
    std::istringstream input(text);
    std::string line;
    int lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;
        line = trimCopy(line);
        if (line.empty()) {
            continue;
        }

        const size_t comma = line.rfind(',');
        if (comma == std::string::npos) {
            return fail(lineNumber,
                        "Line " + std::to_string(lineNumber) +
                            ": missing comma between token value and token type.");
        }

        const std::string value = trimCopy(line.substr(0, comma));
        const std::string typeName = trimCopy(line.substr(comma + 1));

        if (value.empty()) {
            return fail(lineNumber,
                        "Line " + std::to_string(lineNumber) +
                            ": token value is empty.");
        }
        if (typeName.empty()) {
            return fail(lineNumber,
                        "Line " + std::to_string(lineNumber) +
                            ": token type is empty.");
        }

        TokenType type = ERROR;
        if (!tokenTypeFromName(typeName, type)) {
            return fail(lineNumber,
                        "Line " + std::to_string(lineNumber) +
                            ": unknown token type '" + typeName + "'.");
        }
        if (type == ERROR) {
            return fail(lineNumber,
                        "Line " + std::to_string(lineNumber) +
                            ": ERROR tokens are not valid input (value '" + value + "').");
        }
        if (type == ENDOFFILE) {
            return fail(lineNumber,
                        "Line " + std::to_string(lineNumber) +
                            ": ENDOFFILE is not a valid input token; end the list after "
                            "the last token.");
        }

        result.tokens.push_back(Token{ type, value });
    }

    if (result.tokens.empty()) {
        return fail(-1, "Token list is empty.");
    }

    result.success = true;
    result.errorLine = -1;
    return result;
}

TokenLoadResult loadTokensFromFile(const std::string& path) {
    if (path.empty()) {
        return fail(-1, "No file path provided.");
    }

    std::ifstream input(path);
    if (!input) {
        return fail(-1, "Cannot open file: " + path);
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        return fail(-1, "Cannot read file: " + path);
    }

    return loadTokensFromText(buffer.str());
}

std::string tokensToText(const std::vector<Token>& tokens) {
    std::string text;
    for (size_t i = 0; i < tokens.size(); ++i) {
        if (i > 0) {
            text += '\n';
        }
        text += tokens[i].value;
        text += ", ";
        text += tokenName(tokens[i].type);
    }
    return text;
}
