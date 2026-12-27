#pragma once

#include "symbols_table.hpp"
#include "ast.hpp"
#include "token.hpp"

#include <vector>
#include <string>
#include <memory>

namespace SemanticAst {
    enum class Kind {
        VariableDeclaration,
        FunctionDeclaration,
        Block,
        IfStatement,
        WhileStatement,
        ReturnStatement,
        Assignment,
        BinaryExpression,
        UnaryExpression,
        FunctionCall,
        Identifier,
        Literal,
        ExprStmt
    };

    struct SemanticASTNode {
        Kind kind;

        // Original parser node, useful for source locations.
        const ASTNode* source;

        SemanticASTNode(Kind kind, const ASTNode* source)
            : kind(kind), source(source) {}

        virtual ~SemanticASTNode() = default;
    };

    struct Statement : SemanticASTNode {
        using SemanticASTNode::SemanticASTNode;
    };

    struct Expression : SemanticASTNode {
        std::string resolved_type;

        using SemanticASTNode::SemanticASTNode;
    };

    struct ExprStmt : Statement {
        std::unique_ptr<Expression> expr;

        ExprStmt(const ASTNode* source)
            : Statement(Kind::ExprStmt, source) {}
    };
    
    struct VariableDeclaration : Statement {
        SymbolsTable::Symbol* symbol = nullptr;
        std::unique_ptr<Expression> initializer;

        VariableDeclaration(const ASTNode* source)
            : Statement(Kind::VariableDeclaration, source) {}
    };

    struct IfStatement : Statement {
        std::unique_ptr<Expression> condition;
        std::vector<std::unique_ptr<Statement>> then_branch;
        std::vector<std::unique_ptr<Statement>> else_branch;

        IfStatement(const ASTNode* source)
            : Statement(Kind::IfStatement, source) {}
    };

    struct WhileStatement : Statement {
        std::unique_ptr<Expression> condition;
        std::vector<std::unique_ptr<Statement>> body;

        WhileStatement(const ASTNode* source)
            : Statement(Kind::WhileStatement, source) {}
    };

    struct ReturnStatement : Statement {
        std::unique_ptr<Expression> value = nullptr;

        ReturnStatement(const ASTNode* source)
            : Statement(Kind::ReturnStatement, source) {}
    };  

    struct Assignment : Statement {
        SymbolsTable::Symbol* assigned_var;
        std::unique_ptr<Expression> value_expr;

        Assignment(const ASTNode* source)
            : Statement(Kind::Assignment, source) {}
    };

    struct FunctionDefinition : Statement {
        SymbolsTable::Symbol* symbol = nullptr;

        std::vector<std::unique_ptr<VariableDeclaration>> parameters;

        std::vector<std::unique_ptr<Statement>> body;

        FunctionDefinition(const ASTNode* source)
            : Statement(Kind::FunctionDeclaration, source) {}
    };

    struct BinaryExpression : Expression {
        Token op;
        std::unique_ptr<Expression> lhs;
        std::unique_ptr<Expression> rhs;

        BinaryExpression(const ASTNode* source)
            : Expression(Kind::BinaryExpression, source) {}
    };

    struct UnaryExpression : Expression {
        Token op;
        std::unique_ptr<Expression> operand; 

        bool postfix = false;

        UnaryExpression(const ASTNode* source)
            : Expression(Kind::UnaryExpression, source) {}
    };

    struct VariableExpression : Expression {
        SymbolsTable::Symbol* symbol = nullptr;

        VariableExpression(const ASTNode* source)
            : Expression(Kind::Identifier, source) {}
    };

    struct LiteralExpression : Expression {
        Token value;
        std::optional<double> float_conversion = std::nullopt;
        std::optional<std::int64_t> int_conversion = std::nullopt;

        LiteralExpression(const ASTNode* source)
            : Expression(Kind::Literal, source) {}
    };

    struct FunctionCall : Expression {
        FunctionDefinition* function = nullptr;
        std::vector<std::unique_ptr<Expression>> arguments;

        FunctionCall(const ASTNode* source)
            : Expression(Kind::FunctionCall, source) {}
    };
}