// ===========================================================================
// BasicStatements.cpp  --  OWNER: MEMBER 3 (Basic Statements)
//
// Grammar productions implemented here:
//   assign-stmt -> identifier := exp
//   read-stmt   -> read identifier
//   write-stmt  -> write exp
// ===========================================================================

#include "Parser.h"

// MEMBER 3
// identifier := exp
// Expected AST:
//   AssignStmt -> [0] Identifier node (the target variable, value = name)
//                 [1] expression node
// Use expect(IDENTIFIER, ...), currentToken().value, expect(ASSIGN, ...),
// parseExpression(), makeNode(), addChild() and freeTree() on failure.
ASTNode* Parser::parseAssignStmt() {
    if (!check(IDENTIFIER)) {
        expect(IDENTIFIER, "at the start of an assignment");
        return nullptr;
    }

    const std::string variableName = currentToken().value;
    if (!expect(IDENTIFIER, "at the start of an assignment") ||
        !expect(ASSIGN, "after the assignment target")) {
        return nullptr;
    }

    ASTNode* expression = parseExpression();
    if (expression == nullptr) {
        return nullptr;
    }

    ASTNode* assignment = makeNode(NodeKind::AssignStmt);
    addChild(assignment, makeNode(NodeKind::Identifier, variableName));
    addChild(assignment, expression);
    return assignment;
}

// MEMBER 3
// read identifier
// Expected AST:
//   ReadStmt -> [0] Identifier node (value = name)
// Use expect(READ, ...), expect(IDENTIFIER, ...), makeNode(), addChild() and
// freeTree() on failure.
ASTNode* Parser::parseReadStmt() {
    if (!expect(READ, "at the start of a read statement")) {
        return nullptr;
    }

    if (!check(IDENTIFIER)) {
        expect(IDENTIFIER, "after 'read'");
        return nullptr;
    }

    const std::string variableName = currentToken().value;
    if (!expect(IDENTIFIER, "after 'read'")) {
        return nullptr;
    }

    ASTNode* statement = makeNode(NodeKind::ReadStmt);
    addChild(statement, makeNode(NodeKind::Identifier, variableName));
    return statement;
}

// MEMBER 3
// write exp
// Expected AST:
//   WriteStmt -> [0] expression node
// Use expect(WRITE, ...), parseExpression(), makeNode(), addChild() and
// freeTree() on failure.
ASTNode* Parser::parseWriteStmt() {
    if (!expect(WRITE, "at the start of a write statement")) {
        return nullptr;
    }

    ASTNode* expression = parseExpression();
    if (expression == nullptr) {
        return nullptr;
    }

    ASTNode* statement = makeNode(NodeKind::WriteStmt);
    addChild(statement, expression);
    return statement;
}
