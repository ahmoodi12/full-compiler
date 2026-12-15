#pragma once

#include "combined_include.hpp"
#include "compiler_cxt.hpp"
#include "ast.hpp"
#include "token.hpp"
#include "lexer.hpp"
#include "error_info.hpp"
#include "rule_base.hpp"
#include "json_validator.hpp"

#include <unordered_map>
#include <vector>

class PrattParser {
public:
    
    // TODO: add a way to differ from parenthises, brackets and braces, so that "[)" is an error, and not a valid wrapper.
    enum TypeMask : uint32_t {
        None = 0,
        Value = 1 << 0,
        Prefix = 1 << 1,
        Infix = 1 << 2,
        Postfix = 1 << 3,
        Ternary = 1 << 4,
        OpeningWrapper = 1 << 5,
        ClosingWrapper = 1 << 6,
        ArgSep = 1 << 7,
        TernarySeperator = 1 << 8,
        ExprTerminator = 1 << 9,
        FuncCall = 1 << 10,
    };

    struct Rule : RuleBase {
        uint32_t type_mask = 0;
        uint16_t lbp = 0;
        uint16_t rbp = 0;
        int matching_wrapper;  // for opening and closing wrappers, index into rules
    };

    struct ExprResult {
        ASTNode node;
        ErrorInfo error;
    };

    const std::unordered_map<std::string, TypeMask> type_map = {
        {"value", Value},
        {"prefix", Prefix},
        {"infix", Infix},
        {"postfix", Postfix},
        {"ternary", Ternary},
        {"opening wrapper", OpeningWrapper},
        {"closing wrapper", ClosingWrapper},
        {"argument separator", ArgSep},
        {"ternary separator", TernarySeperator},
        {"expr terminator", ExprTerminator},
        {"func call", FuncCall}
    };

    using T = JsonType;

    JsonValidator<ordered_json>::Schema json_schema {
        "expr definitions", T::Object, {
            {".+", T::Object, {
                {"([rl]bp|precedence)", T::Int, {}, true},
                {"associativity", T::String, {}, true},
                {"(postfix bp|prefix bp)", T::Int, {}, true},
                {"types", T::Array, {
                    {"(func call|value|prefix|infix|postfix|opening wrapper|closing wrapper|ternary separator|ternary|argument separator|expr terminator)", T::String}
                }},
                {"matching wrapper", T::String, {}, true}
            }}
        }};

    CompilerCxt& cxt;
    Lexer& lexer;
    JsonValidator<ordered_json> json_validator;

    std::vector<Rule> rules;
    std::unordered_map<uint32_t, Rule*> by_id;
    std::unordered_map<std::string, Rule*> by_label;

    std::vector<Token>* tokens = nullptr;
    int64_t& pos;

    PrattParser(CompilerCxt &cxt, int64_t &pos, Lexer &lex, std::filesystem::path file = "");

    void load_json(ordered_json& data);

    PrattParser::ExprResult parse_atom();

    PrattParser::ExprResult parse_expr(uint16_t rbp);

    static bool valid_expr(PrattParser::ExprResult& expr);

private:
    static bool has(uint32_t mask, TypeMask t);

    std::pair<PrattParser::Rule*, ErrorInfo> find_rule(const Token & t);

};