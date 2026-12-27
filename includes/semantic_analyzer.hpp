#pragma once

#include "symbols_table.hpp"
#include "semantic_ast.hpp"
#include "compiler_cxt.hpp"
#include "ast.hpp"
#include "parser.hpp"

#include <filesystem>
#include <functional>
#include <unordered_map>
#include <vector>
#include <string>

class SemanticConfigLoader;

class SemanticAnalyzer {
public:
    struct Type {
        std::string compiler_type;
        std::string token_label;
        std::string langauge_type_name;   // stores the type the same way it is represented in the language for example string in cpp is string but in python is str, if this was compiling python then str would be stored here.
    };

    SymbolsTable symbols_table;
    std::unique_ptr<SemanticConfigLoader> config_loader;

    CompilerCxt& cxt;
    Parser& parser;
    std::filesystem::path& parser_config;

    std::unordered_map<std::string, Type> type_descriptions;

    std::unordered_map<
        std::string,
        std::function<std::unique_ptr<SemanticAst::Statement>(const ASTNode&, bool)>>
        statement_analyzers = {
        {"declaration stmt", [this](const ASTNode& node, bool is_in_loop) {
            return analyze_variable_declaration(node, is_in_loop);
        }},
        {"if stmt", [this](const ASTNode& node, bool is_in_loop) {
            return analyze_if_statement(node, is_in_loop);
        }},
        {"function stmt", [this](const ASTNode& node, bool is_in_loop) {
            return analyze_function_definition(node, is_in_loop);
        }},
        {"while stmt", [this](const ASTNode& node, bool is_in_loop) {
            return analyze_while_statement(node, is_in_loop);
        }},
        {"assignment stmt", [this](const ASTNode& node, bool is_in_loop) {
            return analyze_assignment(node, is_in_loop);
        }}
    };

    std::unordered_map<std::string, std::vector<std::string>> stmt_captures = {
        {"declaration stmt", {"type", "var name"}},
        {"if stmt", {"condition"}},
        {"while stmt", {"condition"}},
        {"function stmt", {"func name", "return type"}},
        {"assignment stmt", {"assigned var", "value"}}
    };

    std::vector<SemanticAst::Statement> run(std::vector<ASTNode>& input);

    SemanticAnalyzer(std::filesystem::path file, std::filesystem::path &&Parser_config, Parser &parser, CompilerCxt &Cxt);
    ~SemanticAnalyzer() noexcept;

    void check_capture(std::unordered_set<std::string> &captures, std::string &capture, std::string &stmt);

    void validate_parser_grammar();

    std::unique_ptr<SemanticAst::Expression> analyze_expr(const ASTNode& node);

    std::unique_ptr<SemanticAst::Statement> analyze_stmt(const ASTNode &node, bool is_in_loop = false);

    std::unique_ptr<SemanticAst::VariableDeclaration>
    analyze_variable_declaration(const ASTNode& node, bool is_in_loop);

    std::unique_ptr<SemanticAst::Assignment> 
    analyze_assignment(const ASTNode &node, bool is_in_loop);

    std::unique_ptr<SemanticAst::FunctionDefinition>
    analyze_function_definition(const ASTNode& node, bool is_in_loop);

    std::unique_ptr<SemanticAst::IfStatement>
    analyze_if_statement(const ASTNode& node, bool is_in_loop);
    
    std::unique_ptr<SemanticAst::WhileStatement> 
    analyze_while_statement(const ASTNode &node, bool is_in_loop);
};