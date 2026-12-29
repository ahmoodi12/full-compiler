#pragma once

#include "symbols_table.hpp"
#include "ast.hpp"
#include "token.hpp"
#include "ansi_colors.hpp"

#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <utility>
#include <variant>


namespace SemanticAst {
    enum class Kind {
        None,
        VariableDeclaration,
        FunctionDefinition,
        IfStatement,
        WhileStatement,
        Scope,
        ReturnStatement,
        Assignment,
        BinaryExpression,
        UnaryExpression,
        VariableExpression,
        FunctionCall,
        Identifier,
        IntLiteral,
        FloatLiteral,
        StringLiteral,
        CharLiteral,
        ExprStmt,
        BreakStmt,
        ContinueStmt,
        Void
    };

    struct SemanticASTNode {
        Kind kind;

        // Original parser node, useful for source locations.
        const ASTNode* source;

        SemanticASTNode(Kind kind, const ASTNode* source)
            : kind(kind), source(source) {}

        virtual ~SemanticASTNode() = default;
    };

    struct Statement;

    struct Expression : SemanticASTNode {
        using SemanticASTNode::SemanticASTNode;
        std::string resolved_type;

        // binary / unary
        Token op;
        std::unique_ptr<Expression> lhs;
        std::unique_ptr<Expression> rhs;
        std::unique_ptr<Expression> operand; 

        // var expr
        SymbolsTable::Symbol* symbol = nullptr;
        bool postfix = false;

        // literal 
        Token value;
        double float_conversion;
        std::int64_t int_conversion;
        std::string string_conversion = "";
        char char_conversion;

        // func call
        Statement* function = nullptr;
        std::vector<std::unique_ptr<Expression>> arguments;
    };

    struct Statement : SemanticASTNode {
        using SemanticASTNode::SemanticASTNode;

        // expr stmt
        std::unique_ptr<Expression> expr;

        SymbolsTable::Symbol* symbol = nullptr;
        std::unique_ptr<Expression> initializer;
        std::vector<std::unique_ptr<Statement>> parameters;

        std::unique_ptr<Expression> condition;
        std::vector<std::unique_ptr<Statement>> body;
        std::vector<std::unique_ptr<Statement>> else_branch;

        // return stmt         
        std::unique_ptr<Expression> value = nullptr;

        // assigment         
        SymbolsTable::Symbol* assigned_var = nullptr;
        std::unique_ptr<Expression> value_expr;
    };



class SemanticASTPrinter {
private:
    struct NodeEntry {
        std::string label;

        const SemanticAst::Statement* statement = nullptr;
        const SemanticAst::Expression* expression = nullptr;

        const std::vector<
            std::unique_ptr<SemanticAst::Statement>
        >* block = nullptr;

        std::string text;
    };

public:
    static void print(
        const std::vector<
            std::unique_ptr<SemanticAst::Statement>
        >* root
    ) {
        using namespace ansiColors;

        std::cout << bold << cyan
                  << "\n===== SEMANTIC AST =====\n"
                  << reset;

        if (!root) {
            std::cout << red << "empty semantic AST\n" << reset;
            return;
        }

        for (size_t i = 0; i < root->size(); ++i) {
            print_statement(
                (*root)[i].get(),
                "",
                i + 1 == root->size()
            );

            std::cout << '\n';
        }

        std::cout << bold << cyan
                  << "========================\n"
                  << reset;
    }

private:
    static void print_symbol(const SymbolsTable::Symbol* symbol) {
        using namespace ansiColors;

        if (!symbol) {
            std::cout << red << "<null>" << reset;
            return;
        }

        std::cout << bright_green << symbol->name << reset;
    }

    static void print_token(const Token& token) {
        using namespace ansiColors;

        if (token.id != -1) {
            std::cout << orange << token.id << reset;
        }

        std::cout << " "
                  << bright_green << token.label << reset;

        if (!token.data.empty()) {
            std::cout << " "
                      << bright_white << token.data << reset;
        }
    }

    static void print_type(const Expression& expression) {
        using namespace ansiColors;

        std::cout << " "
                  << dim << "["
                  << expression.resolved_type
                  << "]" << reset;
    }

    static void print_connector(
        const std::string& prefix,
        bool last
    ) {
        if (!prefix.empty()) {
            std::cout << prefix << (last ? "'- " : "|-- ");
        }
    }

    static void print_edge_label(const std::string& label) {
        using namespace ansiColors;

        if (!label.empty()) {
            std::cout << bright_magenta << '@' << reset
                      << bright_blue << label << reset
                      << " = ";
        }
    }

    static void print_text_child(
        const std::string& text,
        const std::string& prefix,
        bool last
    ) {
        print_connector(prefix, last);
        std::cout << text << '\n';
    }

    static void print_block(
        const std::vector<
            std::unique_ptr<Statement>
        >* statements,
        const std::string& prefix,
        bool last,
        const std::string& label
    ) {
        using namespace ansiColors;

        print_connector(prefix, last);
        print_edge_label(label);

        std::cout << bright_yellow << "#block" << reset << '\n';

        if (!statements)
            return;

        const std::string child_prefix =
            prefix + (last ? "    " : "|   ");

        for (size_t i = 0; i < statements->size(); ++i) {
            print_statement(
                (*statements)[i].get(),
                child_prefix,
                i + 1 == statements->size()
            );
        }
    }

    static void print_children(
        const std::vector<NodeEntry>& children,
        const std::string& prefix,
        bool last
    ) {
        const std::string child_prefix =
            prefix + (last ? "    " : "|   ");

        for (size_t i = 0; i < children.size(); ++i) {
            const auto& child = children[i];
            const bool child_is_last = i + 1 == children.size();

            if (child.block) {
                print_block(
                    child.block,
                    child_prefix,
                    child_is_last,
                    child.label
                );
            }
            else if (child.statement) {
                print_statement(
                    child.statement,
                    child_prefix,
                    child_is_last,
                    child.label
                );
            }
            else if (child.expression) {
                print_expression(
                    child.expression,
                    child_prefix,
                    child_is_last,
                    child.label
                );
            }
            else {
                print_connector(child_prefix, child_is_last);
                print_edge_label(child.label);
                std::cout << child.text << '\n';
            }
        }
    }

    static void print_statement(
        const Statement* statement,
        const std::string& prefix,
        bool last,
        const std::string& edge_label = ""
    ) {
        using namespace SemanticAst;
        using namespace ansiColors;

        if (!statement)
            return;

        const Statement& n = *statement;

        print_connector(prefix, last);
        print_edge_label(edge_label);

        std::vector<NodeEntry> children;

        switch (n.kind) {

            case Kind::FunctionDefinition: {
                std::cout << bright_green
                          << "function stmt"
                          << reset;

                if (n.symbol) {
                    children.push_back({
                        "func name", nullptr, nullptr, nullptr,
                        n.symbol->name
                    });

                    children.push_back({
                        "return type", nullptr, nullptr, nullptr,
                        n.symbol->type
                    });
                }

                for (const auto& parameter : n.parameters) {
                    children.push_back({
                        "parameter",
                        parameter.get(),
                        nullptr,
                        nullptr,
                        ""
                    });
                }

                children.push_back({
                    "body",
                    nullptr,
                    nullptr,
                    &n.body,
                    ""
                });

                break;
            }

            case Kind::VariableDeclaration: {
                std::cout << bright_green
                          << "declaration stmt"
                          << reset;

                if (n.symbol) {
                    children.push_back({
                        "type", nullptr, nullptr, nullptr,
                        n.symbol->type
                    });

                    children.push_back({
                        "var name", nullptr, nullptr, nullptr,
                        n.symbol->name
                    });
                }

                if (n.initializer) {
                    children.push_back({
                        "initializer",
                        nullptr,
                        n.initializer.get(),
                        nullptr,
                        ""
                    });
                }

                break;
            }

            case Kind::IfStatement: {
                std::cout << bright_green
                          << "if stmt"
                          << reset;

                if (n.condition) {
                    children.push_back({
                        "condition",
                        nullptr,
                        n.condition.get(),
                        nullptr,
                        ""
                    });
                }

                children.push_back({
                    "body",
                    nullptr,
                    nullptr,
                    &n.body,
                    ""
                });

                if (!n.else_branch.empty()) {
                    children.push_back({
                        "else stmt",
                        nullptr,
                        nullptr,
                        &n.else_branch,
                        ""
                    });
                }

                break;
            }

            case Kind::WhileStatement: {
                std::cout << bright_green
                          << "while stmt"
                          << reset;

                if (n.condition) {
                    children.push_back({
                        "condition",
                        nullptr,
                        n.condition.get(),
                        nullptr,
                        ""
                    });
                }

                children.push_back({
                    "body",
                    nullptr,
                    nullptr,
                    &n.body,
                    ""
                });

                break;
            }

            case Kind::Scope: {
                std::cout << bright_green
                          << "scope"
                          << reset;

                children.push_back({
                    "body",
                    nullptr,
                    nullptr,
                    &n.body,
                    ""
                });
                break;
            }

            case Kind::ReturnStatement: {
                std::cout << bright_green
                          << "return stmt"
                          << reset;

                if (n.value) {
                    children.push_back({
                        "value",
                        nullptr,
                        n.value.get(),
                        nullptr,
                        ""
                    });
                }

                break;
            }

            case Kind::Assignment: {
                std::cout << bright_green
                          << "assignment stmt"
                          << reset;

                children.push_back({
                    "assigned var",
                    nullptr,
                    nullptr,
                    nullptr,
                    n.assigned_var
                        ? n.assigned_var->name
                        : "<null>"
                });

                if (n.value_expr) {
                    children.push_back({
                        "value",
                        nullptr,
                        n.value_expr.get(),
                        nullptr,
                        ""
                    });
                }

                break;
            }

            case Kind::ExprStmt: {
                std::cout << bright_green
                          << "expression stmt"
                          << reset;

                if (n.expr) {
                    children.push_back({
                        "",
                        nullptr,
                        n.expr.get(),
                        nullptr,
                        ""
                    });
                }

                break;
            }

            default:
                std::cout << red
                          << "invalid statement kind"
                          << reset;
                break;
        }

        std::cout << '\n';
        print_children(children, prefix, last);
    }

    static void print_expression(
        const Expression* expression,
        const std::string& prefix,
        bool last,
        const std::string& edge_label = ""
    ) {
        using namespace SemanticAst;
        using namespace ansiColors;

        if (!expression)
            return;

        const Expression& n = *expression;

        print_connector(prefix, last);
        print_edge_label(edge_label);

        std::vector<NodeEntry> children;

        switch (n.kind) {

            case Kind::BinaryExpression: {
                print_token(n.op);
                print_type(n);

                if (n.lhs) {
                    children.push_back({
                        "lhs", nullptr, n.lhs.get(), nullptr, ""
                    });
                }

                if (n.rhs) {
                    children.push_back({
                        "rhs", nullptr, n.rhs.get(), nullptr, ""
                    });
                }

                break;
            }

            case Kind::UnaryExpression: {
                print_token(n.op);

                std::cout << " "
                          << (n.postfix ? "postfix" : "prefix");

                print_type(n);

                if (n.operand) {
                    children.push_back({
                        "operand", nullptr, n.operand.get(), nullptr, ""
                    });
                }

                break;
            }

            case Kind::VariableExpression:
            case Kind::Identifier: {
                std::cout << bright_green
                          << "identifier"
                          << reset
                          << " ";

                print_symbol(n.symbol);
                print_type(n);

                break;
            }

            case Kind::FloatLiteral:
            case Kind::IntLiteral:
            case Kind::StringLiteral:
            case Kind::CharLiteral: {
                print_token(n.value);
                print_type(n);

                break;
            }

            case Kind::FunctionCall: {
                std::cout << bright_green
                          << "function call"
                          << reset
                          << " ";

                if (n.function && n.function->symbol) {
                    print_symbol(n.function->symbol);
                }
                else {
                    std::cout << red
                              << "<null function>"
                              << reset;
                }

                print_type(n);

                for (const auto& argument : n.arguments) {
                    children.push_back({
                        "argument",
                        nullptr,
                        argument.get(),
                        nullptr,
                        ""
                    });
                }

                break;
            }

            default:
                std::cout << red
                          << "invalid expression kind"
                          << reset;
                break;
        }

        std::cout << '\n';
        print_children(children, prefix, last);
    }
};
}