#include "aegis/assistant/grounded/script_definitions.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

namespace aegis::assistant {
namespace {

struct Token {
    enum class Kind { Word, String, Symbol };
    Kind kind = Kind::Symbol;
    std::string text;

    [[nodiscard]] bool isSymbol(char symbol) const {
        return kind == Kind::Symbol && text.front() == symbol;
    }
    [[nodiscard]] bool isWord(std::string_view word) const {
        return kind == Kind::Word && text == word;
    }
};

[[nodiscard]] bool isWordCharacter(char character) {
    return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
}

// The end of the string or character literal that starts at `begin`, past its closing quote.
[[nodiscard]] std::size_t literalEnd(std::string_view code, std::size_t begin) {
    std::size_t at = begin + 1;
    while (at < code.size() && code[at] != code[begin] && code[at] != '\n') {
        at += code[at] == '\\' ? 2U : 1U;
    }
    return std::min(at + 1, code.size());
}

// Words, string literals and symbols, without comments and white space. Enough to find a type's
// name; it is not a C++ parser.
[[nodiscard]] std::vector<Token> tokensOf(std::string_view code) {
    std::vector<Token> tokens;
    std::size_t at = 0;
    while (at < code.size()) {
        const char character = code[at];
        std::size_t end = at + 1;
        if (code.substr(at, 2) == "//") {
            end = std::min(code.find('\n', at), code.size());
        } else if (code.substr(at, 2) == "/*") {
            const std::size_t close = code.find("*/", at + 2);
            end = close == std::string_view::npos ? code.size() : close + 2;
        } else if (character == '"' ||
                   (character == '\'' && (at == 0 || !isWordCharacter(code[at - 1])))) {
            end = literalEnd(code, at);
            if (character == '"' && end - at >= 2) {
                tokens.push_back(
                    {Token::Kind::String, std::string(code.substr(at + 1, end - at - 2))});
            }
        } else if (isWordCharacter(character)) {
            while (end < code.size() && isWordCharacter(code[end])) {
                ++end;
            }
            tokens.push_back({Token::Kind::Word, std::string(code.substr(at, end - at))});
        } else if (std::isspace(static_cast<unsigned char>(character)) == 0) {
            tokens.push_back({Token::Kind::Symbol, std::string(1, character)});
        }
        at = end;
    }
    return tokens;
}

struct Script {
    std::string path;
    std::vector<Token> tokens;
};

[[nodiscard]] bool contains(std::span<const std::string> values, std::string_view value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

// `typeName = "Health"` or `typeName{"Health"}`.
[[nodiscard]] bool definesComponent(const Script& script, std::span<const std::string> names) {
    const std::vector<Token>& tokens = script.tokens;
    for (std::size_t at = 0; at + 2 < tokens.size(); ++at) {
        if (tokens[at].isWord("typeName") &&
            (tokens[at + 1].isSymbol('=') || tokens[at + 1].isSymbol('{')) &&
            tokens[at + 2].kind == Token::Kind::String && contains(names, tokens[at + 2].text)) {
            return true;
        }
    }
    return false;
}

// Whether the tokens at `at` start `class Name ... {` or `struct Name ... {`, not a forward
// declaration.
[[nodiscard]] bool declaresClassAt(const std::vector<Token>& tokens, std::size_t at) {
    if (at + 2 >= tokens.size() || !(tokens[at].isWord("class") || tokens[at].isWord("struct")) ||
        tokens[at + 1].kind != Token::Kind::Word) {
        return false;
    }
    const Token& after = tokens[at + 2];
    return after.isSymbol('{') || after.isSymbol(':') || after.isWord("final");
}

// The classes whose describe() names one of `systems` with `.name("Patrol")`: the class of the
// closest `Class::describe` or class declaration before it.
void addSystemClasses(const Script& script, std::span<const std::string> systems,
                      std::vector<std::string>& classes) {
    const std::vector<Token>& tokens = script.tokens;
    std::optional<std::string> current;
    for (std::size_t at = 0; at < tokens.size(); ++at) {
        if (declaresClassAt(tokens, at)) {
            current = tokens[at + 1].text;
        } else if (at >= 3 && tokens[at].isWord("describe") && tokens[at - 1].isSymbol(':') &&
                   tokens[at - 2].isSymbol(':')) {
            current = tokens[at - 3].text;
        } else if (current && at + 3 < tokens.size() && tokens[at].isSymbol('.') &&
                   tokens[at + 1].isWord("name") && tokens[at + 2].isSymbol('(') &&
                   tokens[at + 3].kind == Token::Kind::String &&
                   contains(systems, tokens[at + 3].text)) {
            classes.push_back(*current);
        }
    }
}

// The declaration of one of `classes`, or one of its member functions.
[[nodiscard]] bool definesClass(const Script& script, std::span<const std::string> classes) {
    const std::vector<Token>& tokens = script.tokens;
    for (std::size_t at = 0; at + 2 < tokens.size(); ++at) {
        const bool declaration =
            declaresClassAt(tokens, at) && contains(classes, tokens[at + 1].text);
        const bool member = at + 4 < tokens.size() && contains(classes, tokens[at].text) &&
                            tokens[at + 1].isSymbol(':') && tokens[at + 2].isSymbol(':') &&
                            tokens[at + 3].kind == Token::Kind::Word &&
                            tokens[at + 4].isSymbol('(');
        if (declaration || member) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool isCppFile(std::string_view path) {
    constexpr std::array<std::string_view, 6> extensions = {".h",  ".hpp", ".cpp",
                                                            ".cc", ".cxx", ".inl"};
    return std::any_of(extensions.begin(), extensions.end(),
                       [path](std::string_view extension) { return path.ends_with(extension); });
}

} // namespace

std::vector<std::string> scriptsDefining(const ProjectSourceReader& scripts,
                                         std::span<const std::string> componentTypes,
                                         std::span<const std::string> systems) {
    std::vector<std::string> paths;
    if (componentTypes.empty() && systems.empty()) {
        return paths;
    }
    std::vector<Script> files;
    for (std::string& path : scripts.listScripts()) {
        if (!isCppFile(path)) {
            continue;
        }
        if (const std::optional<std::string> code = scripts.readScript(path)) {
            files.push_back({std::move(path), tokensOf(*code)});
        }
    }
    std::vector<std::string> classes;
    for (const Script& file : files) {
        addSystemClasses(file, systems, classes);
    }
    for (Script& file : files) {
        if (definesComponent(file, componentTypes) || definesClass(file, classes)) {
            paths.push_back(std::move(file.path));
        }
    }
    std::sort(paths.begin(), paths.end());
    return paths;
}

} // namespace aegis::assistant
