#include "Parser.h"

ASTNode* Parser::parseStatementSequence() {
    ASTNode* seq = makeNode(NodeKind::StmtSequence);

    ASTNode* first = parseStatement();
    if (!first) { freeTree(seq); return nullptr; }
    addChild(seq, first);

    while (match(SEMICOLON)) {
        ASTNode* next = parseStatement();
        if (!next) { freeTree(seq); return nullptr; }
        addChild(seq, next);
    }
    return seq;
}

ASTNode* Parser::parseStatement() {
    switch (currentToken().type) {
        case IF:         return parseIfStmt();
        case REPEAT:     return parseRepeatStmt();
        case IDENTIFIER: return parseAssignStmt();
        case READ:       return parseReadStmt();
        case WRITE:      return parseWriteStmt();
        default:
            error("Expected a statement (if, repeat, identifier, read or write) but found " +
                  describeToken(currentToken()) + ".");
            return nullptr;
    }
}

ASTNode* Parser::parseIfStmt() {
    if (!expect(IF, "Expected 'if'.")) return nullptr;

    ASTNode* node = makeNode(NodeKind::IfStmt);

    ASTNode* cond = parseExpression();
    if (!cond) { freeTree(node); return nullptr; }
    addChild(node, cond);

    if (!expect(THEN, "Expected 'then' after the if condition.")) {
        freeTree(node); return nullptr;
    }

    ASTNode* thenBranch = parseStatementSequence();
    if (!thenBranch) { freeTree(node); return nullptr; }
    addChild(node, thenBranch);

    if (match(ELSE)) {                                   
        ASTNode* elseBranch = parseStatementSequence();  
        if (!elseBranch) { freeTree(node); return nullptr; }
        addChild(node, elseBranch);                      
    }

    if (!expect(END, "Expected 'end' to close the if statement.")) {
        freeTree(node); return nullptr;
    }
    return node;
}

ASTNode* Parser::parseRepeatStmt() {
    if (!expect(REPEAT, "Expected 'repeat'.")) return nullptr;

    ASTNode* node = makeNode(NodeKind::RepeatStmt);

    ASTNode* body = parseStatementSequence();
    if (!body) { freeTree(node); return nullptr; }
    addChild(node, body);

    if (!expect(UNTIL, "Expected 'until' to close the repeat body.")) {
        freeTree(node); return nullptr;
    }

    ASTNode* cond = parseExpression();
    if (!cond) { freeTree(node); return nullptr; }
    addChild(node, cond);

    return node;
}
