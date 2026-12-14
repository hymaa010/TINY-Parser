#include <string>

#include "Parser.h"

using namespace std;

ASTNode* Parser::parseAssignStmt() {
    const string name = currentToken().value;
    if (!expect(IDENTIFIER, "at the start of an assignment")) {
        return nullptr;
    }
    if (!expect(ASSIGN, "after the variable '" + name + "' in an assignment")) {
        return nullptr;
    }

    ASTNode* expression = parseExpression();
    if (expression == nullptr) {
        error("Expected an expression after ':=' in the assignment to '" + name + "'.");
        return nullptr;
    }

    ASTNode* node = makeNode(NodeKind::AssignStmt);
    ASTNode* target = makeNode(NodeKind::Identifier, name);
    addChild(node, target);
    addChild(node, expression);
    return node;
}

ASTNode* Parser::parseReadStmt() {
    if (!expect(READ, "at the start of a read statement")) {
        return nullptr;
    }

    const string name = currentToken().value;
    if (!expect(IDENTIFIER, "after 'read'")) {
        return nullptr;
    }

    ASTNode* node = makeNode(NodeKind::ReadStmt);
    addChild(node, makeNode(NodeKind::Identifier, name));
    return node;
}

ASTNode* Parser::parseWriteStmt() {
    if (!expect(WRITE, "at the start of a write statement")) {
        return nullptr;
    }

    ASTNode* expression = parseExpression();
    if (expression == nullptr) {
        error("Expected an expression after 'write'.");
        return nullptr;
    }

    ASTNode* node = makeNode(NodeKind::WriteStmt);
    addChild(node, expression);
    return node;
}
