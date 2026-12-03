#include "kasmlang/semantic.h"
#include "kasmlang/parser.h"
#include "kasmlang/statements/statements.h"
#include "utils/integer.h"
#include <algorithm>

bool KasmSemanticAnalyzer::analyze(
    const std::vector<std::unique_ptr<Statement>> &statements,
    std::string &error)
{
    error.clear();
    format_.clear();
    error_filename_.clear();
    error_span_ = {};

    bool has_format_been_set = false;
    bool has_org_been_set = false;
    for (const auto &stmt : statements)
    {
        if(const auto *instStmt =
            dynamic_cast<const InstructionStatement *>(stmt.get()))
        {
            // No operand instructions
            if(
                instStmt->name() == "cli" ||
                instStmt->name() == "sti" ||
                instStmt->name() == "hlt"
            ) {
                if(instStmt->operands().size() != 0)
                {
                    error_filename_ = instStmt->filename();
                    error_span_ = instStmt->span();
                    error = "The '" + instStmt->name() + "' instruction does not take any operands.";
                    return false;
                }
            }
            continue;
        }
        if (const auto *dirStmt =
                dynamic_cast<const DirectiveStatement *>(stmt.get()))
        {

            if (dirStmt->name() == "org")
            {
                const auto &operands = dirStmt->operands();
                if (has_org_been_set)
                {
                    error = "The 'org' directive can only be set once.";
                }
                else if (format_ != "raw")
                {
                    error = "The 'org' directive requires a preceding 'format raw'.";
                }
                else if (operands.size() != 1 || operands.front().empty())
                {
                    error = "Expected one origin expression after 'org'";
                }
                else
                {
                    has_org_been_set = true;
                    continue;
                }
                error_filename_ = dirStmt->filename();
                error_span_ = dirStmt->span();
                return false;
            }
            if (dirStmt->name() == "code16" || dirStmt->name() == "code32" || dirStmt->name() == "code64")
            {
                if (!dirStmt->operands().empty())
                {
                    error = "The '" + dirStmt->name() + "' directive does not take any operands.";
                    return false;
                }
            }
            if (dirStmt->name() == "db")
            {
                if (dirStmt->operands().empty())
                {
                    error = "The 'db' directive requires at least one operand.";
                    return false;
                }

                for (const auto &operand : dirStmt->operands())
                {
                    if (operand.size() == 1 &&
                        (operand.front().kind == "identifier" || operand.front().kind == "directive"))
                    {
                        continue;
                    }
                    if (operand.size() != 1 || operand.front().kind != "integer")
                    {
                        Expression expression;
                        std::optional<Span> error_span;
                        if (!parse_expression(operand, expression, error, &error_span))
                        {
                            error_filename_ = dirStmt->filename();
                            error_span_ = error_span.value_or(dirStmt->span());
                            return false;
                        }
                        continue;
                    }

                    std::uint8_t value;
                    if (!parse_byte(operand.front().text, value))
                    {
                        error_filename_ = dirStmt->filename();
                        error_span_ = operand.front().span;
                        error = "The 'db' directive contains an invalid byte value: " + operand.front().text;
                        return false;
                    }
                }
            }
            if (dirStmt->name() == "dw")
            {
                if (dirStmt->operands().empty())
                {
                    error = "The 'dw' directive requires at least one operand.";
                    return false;
                }

                for (const auto &operand : dirStmt->operands())
                {
                    if (operand.size() == 1 &&
                        (operand.front().kind == "identifier" || operand.front().kind == "directive"))
                    {
                        continue;
                    }
                    if (operand.size() != 1 || operand.front().kind != "integer")
                    {
                        error = "The 'dw' directive expects integer word operands.";
                        return false;
                    }

                    std::uint16_t value;
                    if (!parse_word(operand.front().text, value))
                    {
                        error = "The 'dw' directive contains an invalid word value: " + operand.front().text;
                        return false;
                    }
                }
            }
            if (dirStmt->name() == "dd")
            {
                if (dirStmt->operands().empty())
                {
                    error = "The 'dd' directive requires at least one operand.";
                    return false;
                }

                for (const auto &operand : dirStmt->operands())
                {
                    if (operand.size() == 1 &&
                        (operand.front().kind == "identifier" || operand.front().kind == "directive"))
                    {
                        continue;
                    }
                    if (operand.size() != 1 || operand.front().kind != "integer")
                    {
                        error = "The 'dd' directive expects integer double word operands.";
                        return false;
                    }

                    std::uint32_t value;
                    if (!parse_dword(operand.front().text, value))
                    {
                        error = "The 'dd' directive contains an invalid double word value: " + operand.front().text;
                        return false;
                    }
                }
            }
            if (dirStmt->name() == "dq")
            {
                if (dirStmt->operands().empty())
                {
                    error = "The 'dq' directive requires at least one operand.";
                    return false;
                }

                for (const auto &operand : dirStmt->operands())
                {
                    if (operand.size() == 1 &&
                        (operand.front().kind == "identifier" || operand.front().kind == "directive"))
                    {
                        continue;
                    }
                    if (operand.size() != 1 || operand.front().kind != "integer")
                    {
                        error = "The 'dq' directive expects integer quad word operands.";
                        return false;
                    }

                    std::uint64_t value;
                    if (!parse_qword(operand.front().text, value))
                    {
                        error = "The 'dq' directive contains an invalid quad word value: " + operand.front().text;
                        return false;
                    }
                }
            }
            if (dirStmt->name() == "format")
            {

                if (has_format_been_set)
                {
                    error = "The 'format' directive can only be set once.";
                    return false;
                }
                if (dirStmt->operands().empty())
                {
                    error = "The 'format' directive requires at least one operand.";
                    return false;
                }
                has_format_been_set = true;

                const auto &operands = dirStmt->operands();
                if (operands.size() != 1 ||
                    operands.front().size() != 1 ||
                    operands.front().front().kind != "identifier")
                {
                    error = "The 'format' directive expects one format identifier.";
                    return false;
                }

                std::string format = operands.front().front().text;
                this->format_ = format;
            }
            if (dirStmt->name() == "repeat")
            {
                const auto &operands = dirStmt->operands();
                if (operands.size() != 1 || operands.front().size() < 3)
                {
                    error = "Expected 'repeat <count> <data directive> <value>'";
                    return false;
                }

                const auto &tokens = operands.front();

                auto data = std::find_if(tokens.begin(), tokens.end(), [](const Token &token)
                                         { return token.kind == "directive" &&
                                                  (token.text == "db" || token.text == "dw" ||
                                                   token.text == "dd" || token.text == "dq"); });

                if (data == tokens.end() || data == tokens.begin() ||
                    data + 1 == tokens.end())
                {
                    error = "Expected 'repeat <count> <data directive> <value>'";
                    return false;
                }

                const std::vector<Token> count_tokens(tokens.begin(), data);
                const std::vector<Token> value_tokens(data + 1, tokens.end());

                Expression count_expression;
                Expression value_expression;
                std::optional<Span> error_span;

                if (!parse_expression(count_tokens, count_expression, error, &error_span) ||
                    !parse_expression(value_tokens, value_expression, error, &error_span))
                {
                    if (error_span)
                    {
                        error_filename_ = dirStmt->filename();
                        error_span_ = *error_span;
                    }
                    return false;
                }
            }
        }
    }

    return true;
}
