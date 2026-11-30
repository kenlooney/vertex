#include "kasmlang/parser.h"
#include "kasmlang/statements/instructions.h"
#include "kasmlang/statements/labels.h"

#include <cstdint>
#include <cstddef>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

Token token(std::string kind, std::string text)
{
    static std::size_t begin = 0;
    const std::size_t end = begin + text.size();
    Token result{std::move(kind), std::move(text), Span::set(begin, end)};
    begin = end;
    return result;
}

bool parse_and_evaluate(const std::vector<Token> &tokens,
                        std::uint64_t &value,
                        std::string &error)
{
    Expression expression;
    if (!parse_expression(tokens, expression, error))
    {
        return false;
    }
    return evaluate(expression, expression.root, value, error);
}

bool check_node_span(const Expression &expression, std::size_t index,
                     const std::string &kind, std::size_t begin, std::size_t end)
{
    if (index >= expression.nodes.size())
    {
        std::cerr << "Missing " << kind << " expression node\n";
        return false;
    }
    const Node &node = expression.nodes[index];
    if (node.kind != kind || node.span.begin != begin || node.span.end != end)
    {
        std::cerr << "Expected " << kind << " span [" << begin << ", " << end
                  << "), got " << node.kind << " [" << node.span.begin << ", "
                  << node.span.end << ")\n";
        return false;
    }
    return true;
}

int main()
{
    std::uint64_t value = 0;
    std::string error;
    const std::vector<Token> expression = {
        token("integer", "0xA"),
        token("punctuation", "+"),
        token("integer", "0101b"),
    };

    if (!parse_and_evaluate(expression, value, error) || value != 15)
    {
        std::cerr << "Failed to parse a valid expression: " << error << '\n';
        return 1;
    }
    std::cout << "Parsed expression value: " << value << '\n';

    const std::vector<Token> precedence = {
        token("integer", "2"),
        token("punctuation", "+"),
        token("integer", "3"),
        token("punctuation", "*"),
        token("integer", "4"),
    };
    Expression precedence_tree;
    if (!parse_expression(precedence, precedence_tree, error) || !evaluate(precedence_tree, precedence_tree.root, value, error) || value != 14)
    {
        std::cerr << "Failed to honor operator precedence: " << error << '\n';
        return 1;
    }
    const Node &precedence_root = precedence_tree.nodes[precedence_tree.root];
    const Node &precedence_right = precedence_tree.nodes[precedence_root.right];
    if (precedence_root.kind != "+" || precedence_right.kind != "*")
    {
        std::cerr << "Parser did not preserve operator precedence in the AST\n";
        return 1;
    }

    const std::vector<Token> zero_product = {
        token("integer", "0"),
        token("punctuation", "*"),
        token("integer", "18446744073709551615"),
    };
    if (!parse_and_evaluate(zero_product, value, error) || value != 0)
    {
        std::cerr << "Failed to parse multiplication by zero: " << error << '\n';
        return 1;
    }

    const std::vector<Token> grouped = {
        token("punctuation", "("),
        token("integer", "2"),
        token("punctuation", "+"),
        token("integer", "3"),
        token("punctuation", ")"),
        token("punctuation", "*"),
        token("integer", "4"),
    };
    if (!parse_and_evaluate(grouped, value, error) || value != 20)
    {
        std::cerr << "Failed to parse grouped expression: " << error << '\n';
        return 1;
    }

    const std::vector<Token> grouped_span_tokens = {
        {"punctuation", "(", Span{10, 11}},
        {"integer", "2", Span{11, 12}},
        {"punctuation", "+", Span{12, 13}},
        {"integer", "3", Span{13, 14}},
        {"punctuation", ")", Span{14, 15}},
        {"punctuation", "*", Span{15, 16}},
        {"integer", "4", Span{16, 17}},
    };
    Expression grouped_span_tree;
    if (!parse_expression(grouped_span_tokens, grouped_span_tree, error))
    {
        std::cerr << "Failed to parse grouped span expression: " << error << '\n';
        return 1;
    }
    if (!check_node_span(grouped_span_tree, grouped_span_tree.root, "*", 10, 17))
    {
        return 1;
    }
    const Node &grouped_span_root = grouped_span_tree.nodes[grouped_span_tree.root];
    if (!check_node_span(grouped_span_tree, grouped_span_root.left, "+", 10, 15) || !check_node_span(grouped_span_tree, grouped_span_root.right, "number", 16, 17))
    {
        return 1;
    }
    const Node &grouped_sum = grouped_span_tree.nodes[grouped_span_root.left];
    if (!check_node_span(grouped_span_tree, grouped_sum.left, "number", 11, 12) || !check_node_span(grouped_span_tree, grouped_sum.right, "number", 13, 14))
    {
        return 1;
    }

    const std::vector<Token> position_span_tokens = {
        {"dollardollar", "$$", Span{40, 42}},
        {"punctuation", "-", Span{43, 44}},
        {"dollar", "$", Span{45, 46}},
        {"punctuation", "/", Span{47, 48}},
        {"integer", "2", Span{49, 50}},
    };
    Expression position_span_tree;
    if (!parse_expression(position_span_tokens, position_span_tree, error))
    {
        std::cerr << "Failed to parse position span expression: " << error << '\n';
        return 1;
    }
    if (!check_node_span(position_span_tree, position_span_tree.root, "-", 40, 50))
    {
        return 1;
    }
    const Node &position_span_root = position_span_tree.nodes[position_span_tree.root];
    if (!check_node_span(position_span_tree, position_span_root.left, "dollardollar", 40, 42) || !check_node_span(position_span_tree, position_span_root.right, "/", 45, 50))
    {
        return 1;
    }
    const Node &position_quotient = position_span_tree.nodes[position_span_root.right];
    if (!check_node_span(position_span_tree, position_quotient.left, "dollar", 45, 46) || !check_node_span(position_span_tree, position_quotient.right, "number", 49, 50))
    {
        return 1;
    }

    const std::vector<Token> nested_group = {
        token("punctuation", "("),
        token("integer", "2"),
        token("punctuation", "*"),
        token("punctuation", "("),
        token("integer", "3"),
        token("punctuation", "+"),
        token("integer", "4"),
        token("punctuation", ")"),
        token("punctuation", ")"),
    };
    if (!parse_and_evaluate(nested_group, value, error) || value != 14)
    {
        std::cerr << "Failed to parse nested grouped expression: " << error << '\n';
        return 1;
    }

    const std::vector<Token> unclosed_group = {
        token("punctuation", "("),
        token("integer", "2"),
        token("punctuation", "+"),
        token("integer", "3"),
    };
    if (parse_and_evaluate(unclosed_group, value, error) || error != "Expected ')'")
    {
        std::cerr << "Failed to reject an unclosed group\n";
        return 1;
    }

    const std::vector<Token> arithmetic = {
        token("punctuation", "("),
        token("integer", "3"),
        token("punctuation", "+"),
        token("punctuation", "("),
        token("integer", "2"),
        token("punctuation", "*"),
        token("punctuation", "("),
        token("integer", "20"),
        token("punctuation", "-"),
        token("integer", "5"),
        token("punctuation", ")"),
        token("punctuation", "+"),
        token("integer", "4"),
        token("punctuation", ")"),
        token("punctuation", ")"),
    };
    if (!parse_and_evaluate(arithmetic, value, error) || value != 37)
    {
        std::cerr << "Failed to parse arithmetic expression: " << error << '\n';
        return 1;
    }

    const std::vector<Token> division = {
        token("integer", "20"),
        token("punctuation", "/"),
        token("integer", "5"),
        token("punctuation", "%"),
        token("integer", "3"),
    };
    if (!parse_and_evaluate(division, value, error) || value != 1)
    {
        std::cerr << "Failed to parse division/modulo expression: " << error << '\n';
        return 1;
    }

    const std::vector<Token> division_by_zero = {
        token("integer", "10"),
        token("punctuation", "/"),
        token("integer", "0"),
    };
    if (parse_and_evaluate(division_by_zero, value, error) || error != "Division by zero in expression")
    {
        std::cerr << "Failed to reject division by zero\n";
        return 1;
    }

    const std::vector<Token> overflow = {
        token("integer", "18446744073709551615"),
        token("punctuation", "+"),
        token("integer", "1"),
    };
    std::uint64_t overflow_value = 0;
    if (parse_and_evaluate(overflow, overflow_value, error))
    {
        std::cerr << "Unexpectedly accepted overflow\n";
        return 1;
    }

    const std::vector<Token> statement_tokens = {
        token("label", "start"),
        token("newline", "\n"),
        token("identifier", "mov"),
        token("identifier", "eax"),
        token("punctuation", ","),
        token("integer", "1"),
        token("newline", "\n"),
        token("identifier", "nop"),
    };
    KasmParser statement_parser(statement_tokens);
    std::vector<std::unique_ptr<Statement>> statements;
    if (!statement_parser.parse_statements(statements, error) || statements.size() != 3)
    {
        std::cerr << "Failed to parse statements: " << error << '\n';
        return 1;
    }

    const auto *label = dynamic_cast<LabelStatement *>(statements[0].get());
    const auto *instruction = dynamic_cast<InstructionStatement *>(statements[1].get());
    if (!label || label->name() != "start" || !instruction || instruction->name() != "mov" || instruction->operands().size() != 2)
    {
        std::cerr << "Unexpected parsed statement data\n";
        return 1;
    }

    const std::vector<Token> invalid_expression = {
        {"integer", "1", Span{0, 1}},
        {"punctuation", "+", Span{2, 3}},
        {"punctuation", ")", Span{4, 5}},
    };

    KasmParser invalid_parser(invalid_expression);
    std::string invalid_error;

    if (invalid_parser.run(invalid_error))
    {
        std::cerr << "Expected the expression to fail\n";
        return 1;
    }

    const auto error_span = invalid_parser.error_span();
    if (!error_span || error_span->begin != 4 || error_span->end != 5)
    {
        std::cerr << "Expected the error to point at ')'\n";
        return 1;
    }

    const std::vector<Token> missing_operand = {
        {"integer", "1", Span{0, 1}},
        {"punctuation", "+", Span{2, 3}},
    };

    KasmParser missing_parser(missing_operand);
    std::string missing_error;

    if (missing_parser.run(missing_error))
    {
        std::cerr << "Expected the missing operand to fail\n";
        return 1;
    }

    const auto missing_span = missing_parser.error_span();
    if (!missing_span || missing_span->begin != 3 || missing_span->end != 3)
    {
        std::cerr << "Expected a zero-width span after '+'\n";
        return 1;
    }

    const std::vector<Token> missing_closing = {
        {"punctuation", "(", Span{0, 1}},
        {"integer", "2", Span{1, 2}},
    };

    KasmParser closing_parser(missing_closing);
    std::string closing_error;
    if (closing_parser.run(closing_error))
    {
        std::cerr << "Expected the missing ')' to fail\n";
        return 1;
    }

    const auto closing_span = closing_parser.error_span();
    if (!closing_span || closing_span->begin != 2 || closing_span->end != 2)
    {
        std::cerr << "Expected a zero-width span after '2'\n";
        return 1;
    }

    Expression failed_expression;
    std::string returned_error;
    std::optional<Span> returned_span;

    if (parse_expression(invalid_expression, failed_expression, returned_error, &returned_span))
    {
        std::cerr << "Expected the expression to fail\n";
        return 1;
    }

    if (!returned_span || returned_span->begin != 4 || returned_span->end != 5)
    {
        std::cerr << "Expected parse_expression to return the ')' span\n";
        return 1;
    }

    const std::vector<Token> extra_token = {
        {"integer", "1", Span{0, 1}},
        {"integer", "2", Span{2, 3}},
    };

    Expression extra_expression;
    std::string extra_error;
    std::optional<Span> extra_span;

    if (parse_expression(extra_token, extra_expression, extra_error, &extra_span))
    {
        std::cerr << "Expected the extra token to fail\n";
        return 1;
    }

    if (!extra_span || extra_span->begin != 2 || extra_span->end != 3)
    {
        std::cerr << "Expected the error to point at '2'\n";
        return 1;
    }

    Expression successful_expression;
    std::string successful_error;

    if (!parse_expression(expression, successful_expression, successful_error, &returned_span))
    {
        std::cerr << "Expected the valid expression to succeed\n";
        return 1;
    }

    if (returned_span)
    {
        std::cerr << "Expected the old error span to be cleared\n";
        return 1;
    }

    const std::vector<Token> nested_division = {
        {"integer", "1", Span{0, 1}},
        {"punctuation", "+", Span{1, 2}},
        {"integer", "10", Span{2, 4}},
        {"punctuation", "/", Span{4, 5}},
        {"integer", "0", Span{5, 6}},
    };

    Expression division_tree;
    std::string division_error;
    if (!parse_expression(nested_division, division_tree, division_error))
    {
        std::cerr << "Failed to parse nested division: " << division_error << '\n';
        return 1;
    }

    std::uint64_t division_value = 0;
    std::optional<Span> division_span;
    if (evaluate(division_tree, division_tree.root, division_value,
                 division_error, nullptr, &division_span))
    {
        std::cerr << "Expected division by zero to fail\n";
        return 1;
    }

    if (!division_span || division_span->begin != 2 || division_span->end != 6)
    {
        std::cerr << "Expected the span of '10/0'\n";
        return 1;
    }

    const std::vector<Token> underflow_tokens = {
        {"integer", "1", Span{20, 21}},
        {"punctuation", "-", Span{22, 23}},
        {"integer", "2", Span{24, 25}},
    };

    Expression underflow_tree;
    std::string underflow_error;
    if (!parse_expression(underflow_tokens, underflow_tree, underflow_error))
    {
        std::cerr << "Failed to parse underflow expression\n";
        return 1;
    }

    std::uint64_t underflow_value = 0;
    std::optional<Span> underflow_span;
    if (evaluate(underflow_tree, underflow_tree.root, underflow_value,
                 underflow_error, nullptr, &underflow_span))
    {
        std::cerr << "Expected subtraction underflow\n";
        return 1;
    }

    if (!underflow_span || underflow_span->begin != 20 || underflow_span->end != 25)
    {
        std::cerr << "Expected the span of '1 - 2'\n";
        return 1;
    }
    return 0;
}
