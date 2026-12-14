#include "Parser.h"

// term -> factor { ('*' | '/') factor }
ASTNode* Parser::parseTerm() {
    ASTNode* left = parseFactor();
    if (left == nullptr) {
        return nullptr;
    }
    while (check(MULT) || check(DIV)) {
        const std::string op = currentToken().value;
        advance();
        ASTNode* right = parseFactor();
        if (right == nullptr) {
            freeTree(left);
            return nullptr;
        }
        ASTNode* operation = makeNode(NodeKind::BinaryOp, op);
        addChild(operation, left);
        addChild(operation, right);
        left = operation;
    }

    return left;
}