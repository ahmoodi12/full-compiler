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
        std::pair<std::string, std::string> quotes;
    };

    struct AnalysisContext {
        unsigned int loop_depth = 0;
        const SymbolsTable::Symbol* current_function = nullptr;

        bool is_in_loop() const {
            return loop_depth > 0;
        }

        bool is_in_function() const {
            return current_function != nullptr;
        }
    };


    SymbolsTable symbols_table;
    std::unique_ptr<SemanticConfigLoader> config_loader;

    CompilerCxt& compiler_cxt;
    Parser& parser;
    std::filesystem::path& parser_config;

    std::unordered_map<std::string, Type> type_descriptions;

    std::unordered_map<
        std::string,
        std::function<std::unique_ptr<SemanticAst::Statement>(const ASTNode&, AnalysisContext*)>>
        statement_analyzers = {
        {"declaration stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_variable_declaration(node, cxt);
        }},
        {"if stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_if_statement(node, cxt);
        }},
        {"function stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_function_definition(node, cxt);
        }},
        {"while stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_while_statement(node, cxt);
        }},
        {"assignment stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_assignment(node, cxt);
        }},
        {"return stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_return_statement(node, cxt);
        }},
        {"break stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_break_statement(node, cxt);
        }},
        {"continue stmt", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_continue_statement(node, cxt);
        }},
        {"scope", [this](const ASTNode& node, AnalysisContext* cxt) {
            return analyze_scope(node, cxt);
        }}
    };

    const std::unordered_map<std::string, std::vector<std::string>> stmt_captures = {
        {"declaration stmt", {"type", "var name"}},
        {"if stmt", {"condition"}},
        {"while stmt", {"condition"}},
        {"function stmt", {"func name", "return type"}},
        {"assignment stmt", {"assigned var", "value"}},
    };

    const std::unordered_map<std::string, std::vector<std::string>> var_stmt_captures = {
        //{"#function arg", {"var name"}},
        {"#type", {"base type"}},
    };

    std::unique_ptr<SemanticAst::Statement> 
    analyze_variable_declaration(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement>
    analyze_assignment(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement>
    analyze_function_definition(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement> 
    analyze_if_statement(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement> 
    analyze_while_statement(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement> 
    analyze_scope(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement>
    analyze_return_statement(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement>
    analyze_break_statement(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement>
    analyze_continue_statement(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Expression> 
    analyze_expr(const ASTNode &node, AnalysisContext *cxt);

    std::unique_ptr<SemanticAst::Statement> 
    analyze_stmt(const ASTNode &node, AnalysisContext *cxt);

    std::vector<std::unique_ptr<SemanticAst::Statement>> run(std::vector<ASTNode> &input);

    SemanticAnalyzer(std::filesystem::path file, std::filesystem::path &&Parser_config, Parser &parser, CompilerCxt &Cxt);
    ~SemanticAnalyzer() noexcept;

    void check_capture(std::unordered_set<std::string>& captures, const std::string& capture, const std::string& stmt);

    void validate_parser_statements(std::vector<Parser::Rule> &rules, const std::unordered_map<std::string, std::vector<std::string>> stmt_captures);

};