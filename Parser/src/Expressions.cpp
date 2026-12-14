#include "Parser.h"

ASTNode* Parser::parseExpression() {
    ASTNode* left = parseSimpleExpression();
    if (left == nullptr) {
        return nullptr;
    }

    if (check(LESSTHAN) || check(EQUAL)) {
        const std::string op = currentToken().value;
        advance();
        ASTNode* right = parseSimpleExpression();
        if (right == nullptr) {
            freeTree(left);
            return nullptr;
        }

        ASTNode* comparison = makeNode(NodeKind::BinaryOp, op);
        addChild(comparison, left);
        addChild(comparison, right);
        return comparison;
    }

    return left;
}

ASTNode* Parser::parseSimpleExpression() {
    ASTNode* left = parseTerm();
    if (left == nullptr) {
        return nullptr;
    }

    while (check(PLUS) || check(MINUS)) {
        const std::string op = currentToken().value;
        advance();
        ASTNode* right = parseTerm();
        if (right == nullptr) {
            freeTree(left);
            return nullptr;
        }

        ASTNode* binary = makeNode(NodeKind::BinaryOp, op);
        addChild(binary, left);
        addChild(binary, right);
        left = binary;
    }

    return left;
}
