#include "grammar_loader.hpp"
#include "json.hpp"
#include "utils.hpp"
#include "parser.hpp"

#include <string>

GrammarLoader::GrammarLoader(CompilerCxt& Cxt, Parser& parent) : cxt(Cxt), parser(parent), json_validator(cxt, json_schema) {}

Parser::TokenRule GrammarLoader::make_token_base(Lexer& lexer, std::string token) {
    Parser::TokenRule token_base;
    Lexer::Rule* lex_rule = lexer.find_lex_rule(token);
    if (lex_rule) {
        token_base.id = lex_rule->id;
        token_base.label = lex_rule->label;
    } else {
        token_base.label = token;
    }
    token_base.is_statement(&parser);
    return token_base;
}

Parser::TokenRule GrammarLoader::get_seq_token(ordered_json token) {
    if (token.is_object()) {
        for (auto& [capture_label, capture_token] : token.items()) {
            Parser::TokenRule token_rule = make_token_base(parser.lexer, capture_token);
            token_rule.capture_name = capture_label;
            
            return std::move(token_rule);
        }
    } 
    return std::move(make_token_base(parser.lexer, token));
}

void GrammarLoader::add_seq_tokens(ordered_json& sequence, std::vector<Parser::TokenRule>& tokens) {
    for (auto& token : sequence) {
        tokens.push_back(get_seq_token(token));
    }
}

Parser::Rule GrammarLoader::make_extra_path(
    const std::string& statement_str, 
    ordered_json& pattern,
    std::vector<Parser::TokenRule>& prev_tokens, 
    std::vector<Parser::Rule>& rules, 
    int seq_i) {
    int rule_i = rules.size() - 1;

    Parser::Rule optional_path;

    optional_path.statement = statement_str;

    for (auto& token : prev_tokens) {
        optional_path.pattern.emplace_back(token.copy());
    }

    optional_path.parent_i = rule_i;

    parse_grammar_rule(pattern, statement_str, rules, seq_i + 1);

    return std::move(optional_path);
}

void GrammarLoader::add_or_options(Parser::TokenRule& or_rule, ordered_json sequence) {
    for (auto& option : sequence) {
        Parser::TokenRule opt_rule = get_seq_token(option);
        or_rule.options.push_back(std::move(opt_rule));
    }
}

void GrammarLoader::parse_grammar_rule(
    ordered_json& pattern,
    const std::string& statement_str,
    std::vector<Parser::Rule>& rules, 
    int seq_i) {
    int rule_i = rules.size() - 1;
        
    for (; seq_i < pattern.size(); seq_i++) {
        ordered_json& sequence = pattern[seq_i];

        // solve this getting invalidated.

        if (sequence.is_array()) {
            add_seq_tokens(sequence, rules[rule_i].pattern);
            continue;
        } 
        
        if (sequence.contains("repeat")) {
            Parser::TokenRule token_rule = get_seq_token(sequence.at("repeat"));
            token_rule.repeat = 1;
            if (sequence.contains("separator")) {
                token_rule.separator = std::make_unique<Parser::TokenRule>(get_seq_token(sequence.at("separator")));
            }

            rules[rule_i].pattern.push_back(std::move(token_rule));
            continue;
        }
        
        if (sequence.contains("or")) {
            Parser::TokenRule or_rule;
            add_or_options(or_rule, sequence.at("or"));
            rules[rule_i].pattern.push_back(std::move(or_rule));
            continue;
        } 

        if (sequence.contains("optional or")) {
            make_extra_path(statement_str, pattern, rules[rule_i].pattern, rules, seq_i);

            Parser::TokenRule optional_or_rule;
            add_or_options(optional_or_rule, sequence.at("optional or"));
            rules[rule_i].pattern.push_back(std::move(optional_or_rule));
            continue;
        }

        // optional
        else {
            rules.push_back(make_extra_path(statement_str, pattern, rules[rule_i].pattern, rules, seq_i));

            add_seq_tokens(pattern[seq_i].at("optional"), rules[rule_i].pattern);

            continue;
        }
    }
}


void GrammarLoader::parse_grammar_rules(
    ordered_json& grammar,
    std::vector<Parser::Rule>& rules) {

    for (auto& [statement_str, pattern] : grammar.items()) {
        Parser::Rule rule{statement_str};
        
        if (pattern.empty()) {
            utils::error("the statement rule '" + rule.statement + "' can't have a empty pattern.", cxt);
        }

        if (pattern[0].is_object()) {
            utils::error("the statement rule '" + rule.statement + " patterns first token can't be optional (assumed to be the keyword).", cxt);
        }

        rules.push_back(std::move(rule));

        parse_grammar_rule(pattern, statement_str, rules);

    }
}

void GrammarLoader::load_json(ordered_json data) {
    
    ordered_json grammar = data.at("grammar");

    parse_grammar_rules(utils::json_get<ordered_json>(grammar, "variables", cxt), parser.variable_sub_statements);

    parse_grammar_rules(utils::json_get<ordered_json>(grammar, "statements", cxt), parser.grammar_rules);
    
    if (data.contains("expr definitions")) {
        parser.pratt_parser.load_json(data.at("expr definitions"));
    }
}

void GrammarLoader::load_file(std::filesystem::path& file) {
    ordered_json data = load_and_validate_json<ordered_json>(cxt, file, json_validator);
    
    auto old = cxt.current_file;
    cxt.current_file = &file;

    load_json(data);

    cxt.current_file = old;
}
