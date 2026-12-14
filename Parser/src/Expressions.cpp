// ===========================================================================
// Expressions.cpp  --  OWNER: MEMBER 4 (Expression Parsing)
//
// Grammar productions implemented here:
//   exp        -> simple-exp [ comparison-op simple-exp ]
//   comparison-op -> < | =
//   simple-exp -> term { addop term }
//   addop      -> + | -
//
// Precedence is encoded by the call chain:
//   parseExpression -> parseSimpleExpression -> parseTerm -> parseFactor
// so that `x + y * 5` becomes `+(x, *(y, 5))`.
//
// All arithmetic and comparison nodes are NodeKind::BinaryOp with the operator
// symbol stored in `value` ("+", "-", "<", "="). The two children are the left
// and right operands, in that order.
// ===========================================================================

#include "Parser.h"

// MEMBER 4
// exp -> simple-exp [ ( '<' | '=' ) simple-exp ]
// Expected AST: the simple-expression node, or a BinaryOp with value "<" or
// "=" whose children are the left and right simple expressions.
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

// MEMBER 4
// simple-exp -> term { ( '+' | '-' ) term }
// Expected AST: a left-associative chain of BinaryOp nodes with value "+" or
// "-"; each node has [left, right] children.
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
