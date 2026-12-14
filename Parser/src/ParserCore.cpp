// ===========================================================================
// ParserCore.cpp  --  OWNER: MEMBER 1 (Parser Core and Shared Architecture)
//
// Contains:
//   - AST allocation / cleanup helpers (shared interface, already provided so
//     every member can build trees safely).
//   - Parser construction, token access, error recording.
//   - parse() entry point.
//   - parseProgram() production.
// ===========================================================================

#include "Parser.h"

#include <sstream>

// ---------------------------------------------------------------------------
// AST helpers (shared infrastructure, provided by the skeleton)
// ---------------------------------------------------------------------------

// MEMBER 1
ASTNode* makeNode(NodeKind kind, const std::string& value) {
    return new ASTNode(kind, value);
}

// MEMBER 1
void addChild(ASTNode* parent, ASTNode* child) {
    if (parent != nullptr && child != nullptr) {
        parent->children.push_back(child);
    }
}

// MEMBER 1
void freeTree(ASTNode* node) {
    if (node == nullptr) {
        return;
    }
    for (ASTNode* child : node->children) {
        freeTree(child);
    }
    delete node;
}

// MEMBER 1
const char* nodeKindName(NodeKind kind) {
    switch (kind) {
        case NodeKind::Program:       return "Program";
        case NodeKind::StmtSequence:  return "StmtSequence";
        case NodeKind::IfStmt:        return "IfStmt";
        case NodeKind::RepeatStmt:    return "RepeatStmt";
        case NodeKind::AssignStmt:    return "AssignStmt";
        case NodeKind::ReadStmt:      return "ReadStmt";
        case NodeKind::WriteStmt:     return "WriteStmt";
        case NodeKind::BinaryOp:      return "BinaryOp";
        case NodeKind::Number:        return "Number";
        case NodeKind::Identifier:    return "Identifier";
    }
    return "Unknown";
}

// MEMBER 1
std::string nodeLabel(const ASTNode* node) {
    if (node == nullptr) {
        return "null";
    }
    std::string label = nodeKindName(node->kind);
    if (!node->value.empty()) {
        label += " (";
        label += node->value;
        label += ")";
    }
    return label;
}

// ---------------------------------------------------------------------------
// Parser construction and token access
// ---------------------------------------------------------------------------

// MEMBER 1
Parser::Parser(const std::vector<Token>& tokens)
    : tokens_(tokens), current_(0), hadError_(false), errorMessage_(), errorIndex_(-1) {}

// MEMBER 1
const Token& Parser::currentToken() const {
    static const Token eofToken = { ENDOFFILE, "" };
    if (tokens_.empty() || current_ < 0 || current_ >= static_cast<int>(tokens_.size())) {
        return eofToken;
    }
    return tokens_[current_];
}

// MEMBER 1
const Token& Parser::peekToken(int offset) const {
    static const Token eofToken = { ENDOFFILE, "" };
    const int index = current_ + offset;
    if (index < 0 || index >= static_cast<int>(tokens_.size())) {
        return eofToken;
    }
    return tokens_[index];
}

// MEMBER 1
bool Parser::isAtEnd() const {
    return current_ >= static_cast<int>(tokens_.size());
}

// MEMBER 1
bool Parser::check(TokenType type) const {
    return currentToken().type == type;
}

// MEMBER 1
// Consumes the current token if it has the requested type.
bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    advance();
    return true;
}

// MEMBER 1
// Requires the current token to have `type`; reports a clear error otherwise.
bool Parser::expect(TokenType type, const std::string& context) {
    if (check(type)) {
        advance();
        return true;
    }

    std::string message = "Expected " + tokenName(type);
    if (!context.empty()) {
        message += " " + context;
    }
    message += " but found " + describeToken(currentToken()) + ".";
    error(message);
    return false;
}

// MEMBER 1
// Moves to the next token. Never moves past end of input.
void Parser::advance() {
    if (!isAtEnd()) {
        ++current_;
    }
}

// Records the FIRST error only, so the message stays close to the real cause.
// MEMBER 1
void Parser::error(const std::string& message) {
    if (hadError_) {
        return;
    }
    hadError_ = true;
    errorMessage_ = message;
    errorIndex_ = current_;
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

// MEMBER 1
ParseResult Parser::parse() {
    ParseResult result;
    ASTNode* root = parseProgram();

    if (hadError_ || root == nullptr) {
        freeTree(root);
        result.success = false;
        result.errorMessage = hadError_ ? errorMessage_ : "Parsing failed.";
        result.errorTokenIndex = errorIndex_;
        return result;
    }

    // The whole token list must be consumed by a valid program.
    if (!isAtEnd()) {
        error("Unexpected token after end of program: '" + currentToken().value + "' (" +
              tokenName(currentToken().type) + ").");
        freeTree(root);
        result.success = false;
        result.errorMessage = errorMessage_;
        result.errorTokenIndex = errorIndex_;
        return result;
    }

    result.root = root;
    result.success = true;
    result.errorTokenIndex = -1;
    return result;
}

// ---------------------------------------------------------------------------
// program -> statement-sequence
// ---------------------------------------------------------------------------

// MEMBER 1
// Allocate the root only after the sequence succeeds. parse() checks for leftover tokens.
ASTNode* Parser::parseProgram() {
    ASTNode* sequence = parseStatementSequence();
    if (sequence == nullptr) {
        return nullptr;
    }

    ASTNode* program = makeNode(NodeKind::Program);
    addChild(program, sequence);
    return program;
}
