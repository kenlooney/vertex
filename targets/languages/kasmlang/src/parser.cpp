#include "kasmlang/parser.h"
#include "kasmlang/statements/statements.h"

#include "utils/integer.h"
#include <limits>
#include "vertex/common/token.h"
#include <vector>

std::size_t KasmParser::add_node(Node node)
{
    const std::size_t index = expression_.nodes.size();
    expression_.nodes.push_back(std::move(node));
    return index;
}
std::optional<Span> KasmParser::current_error_span() const
{
    if (!at_end())
    {
        return peek().span;
    }

    if (!get_tokens().empty())
    {
        const std::size_t end = get_tokens().back().span.end;
        return Span{end, end};
    }

    return std::nullopt;
}
bool KasmParser::number(std::size_t &node, std::string &error)
{
    if (at_end() || peek().kind != "integer")
    {
        error_span_ = current_error_span();
        error = "Expected an integer";
        return false;
    }

    const Token &token = peek();
    std::uint64_t value = 0;
    if (!parse_integer(token.text, value))
    {
        error_span_ = current_error_span();
        error = "Invalid integer: " + token.text;
        return false;
    }

    advance();
    node = add_node(Node{"number", value, Node::no_child, Node::no_child, token.span});
    return true;
}

bool KasmParser::primary(std::size_t &node, std::string &error)
{

    if (!at_end() && peek().kind == "punctuation" && peek().text == "(")
    {
        const Token opening = advance();
        // advance(); // Already advanced when capturing 'opening' token

        if (!sum(node, error))
        {
            return false;
        }
        if (at_end() || peek().kind != "punctuation" || peek().text != ")")
        {
            error_span_ = current_error_span();
            error = "Expected ')'";
            return false;
        }

        const Token closing = advance();
        expression_.nodes[node].span = Span{opening.span.begin, closing.span.end};
        return true;
    }
    // TODO: Switch these over to the more meaningful word-like tokens rather than punctuation
    if (!at_end() && (peek().kind == "dollar" || peek().kind == "dollardollar"))
    {
        const Token token = advance();
        node = add_node(Node{
            token.kind,
            0,
            Node::no_child,
            Node::no_child,
            token.span});
        return true;
    }
    return number(node, error);
}

bool KasmParser::sum(std::size_t &node, std::string &error)
{
    if (!product(node, error))
    {
        return false;
    }

    while (!at_end() && peek().kind == "punctuation" && (peek().text == "+" || peek().text == "-"))
    {
        const std::string op = peek().text;
        advance();
        std::size_t right = Node::no_child;
        if (!product(right, error))
        {
            return false;
        }
        const Span span{
            expression_.nodes[node].span.begin,
            expression_.nodes[right].span.end};
        node = add_node(Node{op, 0, node, right, span});
    }
    return true;
}

bool KasmParser::product(std::size_t &node, std::string &error)
{
    if (!primary(node, error))
    {
        return false;
    }

    while (!at_end() && peek().kind == "punctuation" && (peek().text == "*" || peek().text == "/" || peek().text == "%"))
    {
        const std::string op = peek().text;
        advance();
        std::size_t right = Node::no_child;
        if (!primary(right, error))
        {
            return false;
        }

        const Span span{
            expression_.nodes[node].span.begin,
            expression_.nodes[right].span.end};
        node = add_node(Node{op, 0, node, right, span});
    }
    return true;
}

bool KasmParser::run(std::string &error)
{
    error_span_.reset();
    expression_.nodes.clear();
    expression_.root = Node::no_child;

    std::size_t root = Node::no_child;
    if (!sum(root, error))
    {
        return false;
    }
    if (!at_end())
    {
        error_span_ = current_error_span();
        error = "Unexpected token: " + peek().text;
        return false;
    }

    expression_.root = root;
    return true;
}

bool parse_expression(const std::vector<Token> &tokens, Expression &expression, std::string &error, std::optional<Span> *error_span)
{
    if (error_span)
    {
        error_span->reset();
    }
    Expression parsed;
    KasmParser parser(tokens, parsed);
    if (!parser.run(error))
    {
        if (error_span)
        {
            *error_span = parser.error_span();
        }
        return false;
    }

    expression = std::move(parsed);
    return true;
}

bool evaluate(
    const Expression &tree,
    std::size_t index,
    std::uint64_t &value,
    std::string &error,
    const ExpressionPosition *position,
    std::optional<Span> *error_span)
{
    if (error_span)
    {
        error_span->reset();
    }

    if (index >= tree.nodes.size())
    {
        error = "Invalid expression node index";
        return false;
    }

    const Node &node = tree.nodes[index];
    if (node.kind == "number")
    {
        value = node.value;
        return true;
    }
    // TODO: Switch these over to more meaningful word-like tokens rather than punctuation
    if (node.kind == "dollar" || node.kind == "dollardollar")
    {
        if (!position)
        {
            error = "Position tokens require an output position";
            return false;
        }

        value = node.kind == "dollar"
                    ? position->current_offset
                    : position->section_start;
        return true;
    }

    if (node.kind != "+" && node.kind != "-" && node.kind != "*" && node.kind != "/" && node.kind != "%")
    {
        error = "Unknown node kind: " + node.kind;
        return false;
    }

    std::uint64_t left = 0;
    std::uint64_t right = 0;
    if (!evaluate(tree, node.left, left, error, position, error_span))
    {
        return false;
    }
    if (!evaluate(tree, node.right, right, error, position, error_span))
    {
        return false;
    }
    if (node.kind == "+")
    {
        if (left > std::numeric_limits<std::uint64_t>::max() - right)
        {
            if (error_span)
{
    *error_span = node.span;
}
            error = "Integer overflow in expression";
            return false;
        }
        value = left + right;
    }
    else if (node.kind == "-")
    {
        if (left < right)
        {
            if (error_span)
            {
                *error_span = node.span;
            }
            error = "Integer underflow in expression";
            return false;
        }
        value = left - right;
    }
    else if (node.kind == "*")
    {
        if (right != 0 && left > std::numeric_limits<std::uint64_t>::max() / right)
        {
            if (error_span)
            {
                *error_span = node.span;
            }
            error = "Integer overflow in expression";
            return false;
        }
        value = left * right;
    }
    else if (node.kind == "/")
    {
        if (right == 0)
        {
            if (error_span)
            {
                *error_span = node.span;
            }
            error = "Division by zero in expression";
            return false;
        }
        value = left / right;
    }
    else if (node.kind == "%")
    {
        if (right == 0)
        {
            if (error_span)
            {
                *error_span = node.span;
            }
            error = "Modulo by zero in expression";
            return false;
        }
        value = left % right;
    }
    return true;
}

bool KasmParser::parse_statement(
    std::unique_ptr<Statement> &statement,
    std::string &error)
{
    if (at_end())
    {
        error = "Expected a statement";
        return false;
    }
    const Token first = advance();
    if (first.kind == "label")
    {
        statement = std::make_unique<LabelStatement>(first.span, first.text);
        return true;
    }
    const std::size_t begin = first.span.begin;
    std::size_t end = first.span.end;
    std::vector<std::vector<Token>> operands;
    std::vector<Token> operand;

    while (!at_end() && peek().kind != "newline")
    {
        const Token token = advance();
        end = token.span.end;
        if (token.kind == "punctuation" && token.text == ",")
        {
            if (operand.empty())
            {
                error = "Expected an operand before ','.";
                return false;
            }
            operands.push_back(std::move(operand));
            operand.clear();
        }
        else
        {
            operand.push_back(token);
        }
    }
    if (!operand.empty())
    {
        operands.push_back(std::move(operand));
    }
    else if (!operands.empty())
    {
        error = "Statement cannot end with ','.";
        return false;
    }
    if (!at_end())
        advance(); // Consume the newline token if present

    if (first.kind == "identifier")
    {
        statement = std::make_unique<InstructionStatement>(
            Span::set(begin, end),
            first.text,
            std::move(operands));
    }
    else if (first.kind == "directive")
    {
        statement = std::make_unique<DirectiveStatement>(
            Span::set(begin, end),
            first.text,
            std::move(operands));
    }
    else
    {
        error = "Unexpected token at start of statement: " + first.text;
        return false;
    }

    return true;
}

bool KasmParser::parse_statements(std::vector<std::unique_ptr<Statement>> &output, std::string &error)
{
    while (!at_end())
    {
        while (!at_end() && peek().kind == "newline")
            advance();
        if (at_end())
            break;

        std::unique_ptr<Statement> statement;
        if (!parse_statement(statement, error))
            return false;
        output.push_back(std::move(statement));
    }
    return true;
}
