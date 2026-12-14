#include "Parser.h"

ASTNode* Parser::parseFactor() {
    if (check(NUMBER)) {
        const std::string value = currentToken().value;
        advance();
        return makeNode(NodeKind::Number, value);
    }

    if (check(IDENTIFIER)) {
        const std::string value = currentToken().value;
        advance();
        return makeNode(NodeKind::Identifier, value);
    }

    if (match(OPENBRACKET)) {
        ASTNode* expression = parseExpression();
        if (expression == nullptr) {
            return nullptr;
        }
        if (!expect(CLOSEDBRACKET, "after parenthesized expression")) {
            freeTree(expression);
            return nullptr;
        }
        return expression;
    }

    error("Expected a number, identifier or '(' but found " +
          describeToken(currentToken()) + ".");
    return nullptr;
}
