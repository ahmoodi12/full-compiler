#pragma once

#include "symbols_table.hpp"
#include "semantic_ast.hpp"
#include "semantic_config_loader.hpp"
#include "compiler_cxt.hpp"
#include "ast.hpp"
#include "parser.hpp"

#include <filesystem>
#include <functional>
#include <unordered_map>
#include <vector>
#include <string>

class SemanticAnalyzer {
public:
    struct Type {
        std::string compiler_type;
        std::string token_label;
        std::string langauge_type_name;   // stores the type the same way it is represented in the language for example string in cpp is string but in python is str, if this was compiling python then str would be stored here.
    };

    SymbolsTable symbols_table;
    SemanticConfigLoader config_loader;

    CompilerCxt& cxt;
    Parser& parser;
    std::filesystem::path& parser_config;

    std::unordered_map<std::string, Type> type_descriptions;

    std::unordered_map<
        std::string,
        std::function<std::unique_ptr<SemanticAst::Statement>(const ASTNode&)>>
        statement_analyzers = {
        {"declaration stmt", [this](const ASTNode& node) {
            return analyze_variable_declaration(node);
        }},
        {"if stmt", [this](const ASTNode& node) {
            return analyze_if_statement(node);
        }}
        //{"while stmt", [this](const ASTNode& node) { ... }}
    };

    bool permit_global_overshadowing = true;

    std::unordered_map<std::string, std::vector<std::string>> stmt_captures = {
        {"declaration stmt", {"type", "var name"}},
        {"if stmt", {"cond"}},
        {"while stmt", {"cond"}},
        {"function stmt", {"func name", "return type"}}
    };

    void run(std::vector<ASTNode>& input);

    SemanticAnalyzer(std::filesystem::path file, std::filesystem::path Parser_config, Parser &parser, CompilerCxt &Cxt);

    void check_capture(std::unordered_set<std::string> &captures, std::string &capture, std::string &stmt);
    void check_capture(std::unordered_set<std::string> &captures, std::string &&capture, std::string &stmt);

    void validate_parser_grammar();

    std::unique_ptr<SemanticAst::Statement> SemanticAnalyzer::analyze_stmt(const ASTNode& node);

    std::unique_ptr<SemanticAst::Expression> SemanticAnalyzer::analyze_expr(const ASTNode& node);

    std::unique_ptr<SemanticAst::VariableDeclaration>
    analyze_variable_declaration(const ASTNode& node);

    std::unique_ptr<SemanticAst::FunctionDefinition>
    analyze_function_definition(const ASTNode& node);

    std::unique_ptr<SemanticAst::IfStatement>
    analyze_if_statement(const ASTNode& node);
};