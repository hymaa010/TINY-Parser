#include "Parser.h"

#include <sstream>

ASTNode* makeNode(NodeKind kind, const std::string& value) {
    return new ASTNode(kind, value);
}

void addChild(ASTNode* parent, ASTNode* child) {
    if (parent != nullptr && child != nullptr) {
        parent->children.push_back(child);
    }
}

void freeTree(ASTNode* node) {
    if (node == nullptr) {
        return;
    }
    for (ASTNode* child : node->children) {
        freeTree(child);
    }
    delete node;
}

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

Parser::Parser(const std::vector<Token>& tokens)
    : tokens_(tokens), current_(0), hadError_(false), errorMessage_(), errorIndex_(-1) {}

const Token& Parser::currentToken() const {
    static const Token eofToken = { ENDOFFILE, "" };
    if (tokens_.empty() || current_ < 0 || current_ >= static_cast<int>(tokens_.size())) {
        return eofToken;
    }
    return tokens_[current_];
}

const Token& Parser::peekToken(int offset) const {
    static const Token eofToken = { ENDOFFILE, "" };
    const int index = current_ + offset;
    if (index < 0 || index >= static_cast<int>(tokens_.size())) {
        return eofToken;
    }
    return tokens_[index];
}

bool Parser::isAtEnd() const {
    return current_ >= static_cast<int>(tokens_.size());
}

bool Parser::check(TokenType type) const {
    return currentToken().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    advance();
    return true;
}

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

void Parser::advance() {
    if (!isAtEnd()) {
        ++current_;
    }
}

void Parser::error(const std::string& message) {
    if (hadError_) {
        return;
    }
    hadError_ = true;
    errorMessage_ = message;
    errorIndex_ = current_;
}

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

ASTNode* Parser::parseProgram() {
    ASTNode* sequence = parseStatementSequence();
    if (sequence == nullptr) {
        return nullptr;
    }

    ASTNode* program = makeNode(NodeKind::Program);
    addChild(program, sequence);
    return program;
}
