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
    token_base.is_variable_statement(&parser);
    return token_base;
}

void GrammarLoader::add_seq_tokens(ordered_json& sequence, Parser::Rule& rule) {
    for (auto& token : sequence) {
        if (token.is_object()) {
            for (auto& [capture_label, capture_token] : token.items()) {
                Parser::TokenRule token_rule = make_token_base(parser.lexer, capture_token);
                token_rule.capture_name = capture_label;
                
                rule.pattern.push_back(std::move(token_rule));
            }
        } else {
            rule.pattern.push_back(std::move(make_token_base(parser.lexer, token)));
        }
    }
}

void GrammarLoader::parse_grammar_rule(
    ordered_json& pattern,
    const std::string& statement_str,
    std::vector<Parser::Rule>& rules, 
    int seq_i = 0) {
    int rule_i = rules.size() - 1;
        
    for (; seq_i < pattern.size(); seq_i++) {
        ordered_json& sequence = pattern[seq_i];
        Parser::Rule& rule = rules[rule_i];

        if (sequence.is_array()) {
            add_seq_tokens(sequence, rule);
        } else if (sequence.contains("repeat")) {
            Parser::TokenRule token_rule = make_token_base(parser.lexer, sequence.at("repeat"));
            token_rule.repeat = 1;
            if (sequence.contains("separator")) {
                token_rule.separator = std::make_unique<Parser::TokenRule>(make_token_base(parser.lexer, sequence.at("separator")));
            }

            rule.pattern.push_back(std::move(token_rule));

        } else {
            Parser::Rule optional_path;

            optional_path.statement = statement_str;

            for (auto& token : rule.pattern) {
                optional_path.pattern.emplace_back(token.copy());
            }
            
            add_seq_tokens(pattern[seq_i].at("optional"), optional_path);
            
            optional_path.parent_i = rule_i;
            
            rules.push_back(std::move(optional_path));

            parse_grammar_rule(pattern, statement_str, rules, seq_i + 1);
        }
    }
}


void GrammarLoader::parse_grammar_rules(
    ordered_json& grammar,
    std::vector<Parser::Rule>& rules) {

    for (auto& [statement_str, value] : grammar.items()) {
        Parser::Rule rule{statement_str};
        
        auto& pattern = value.at("pattern");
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
