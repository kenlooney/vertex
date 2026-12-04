
/*
 * Copyright (C) 2026 Kenneth Looney
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */
#pragma once
#include <string>
#include "lexer.h"
#include "parser.h"
#include <memory>
#include "statement.h"
#include <cstdint>
#include <vector>
#include "cpu.h"
#include "source_map.h"

class Grammar
{
public:
    Grammar(const std::string &name) : name_(name) {}
    virtual ~Grammar() = default;
    std::string name() const { return name_; }
    void set_source(const Source &source)
    {
        format_.clear();
        source_paths_.clear();
        add_source_path(source.path);
        lexer_ = make_lexer(source);
        parser_ = make_parser(lexer_->tokenize());
    }
    const std::vector<std::string> &source_paths() const { return source_paths_; }
    Lexer *lexer() const { return lexer_.get(); }
    Parser *parser() const { return parser_.get(); }
    virtual bool parse_statements(
        std::vector<std::unique_ptr<Statement>> &statements,
        std::string &error) = 0;
    virtual bool analyze(
        const std::vector<std::unique_ptr<Statement>> &statements,
        std::string &error) = 0;
    virtual bool collect_bytes(
        const std::vector<std::unique_ptr<Statement>> &statements,
        std::vector<std::uint8_t> &output,
        Endianness endianness,
        std::string &error) = 0;
    virtual bool collect_bytes(
        const std::vector<std::unique_ptr<Statement>> &statements,
        std::vector<std::uint8_t> &output,
        Cpu &cpu,
        std::string &error,
        DebugMap *debug_map = nullptr)
    {
        if (debug_map)
        {
            error = "This grammar does not support debug maps";
            return false;
        }
        return collect_bytes(statements, output, cpu.endianness(), error);
    }

private:
    std::string name_;
    std::string format_;
    std::string error_filename_;
    Span error_span_{};
    std::vector<std::string> source_paths_;

public:
    const std::string &format() const { return format_; }
    std::unique_ptr<Lexer> lexer_;
    std::unique_ptr<Parser> parser_;
    const std::string &error_filename() const { return error_filename_; }
    Span error_span() const { return error_span_; }

protected:
    void add_source_path(const std::string &path)
    {
        if (!path.empty())
        {
            source_paths_.push_back(path);
        }
    }
    void set_format(std::string format) { format_ = std::move(format); }
    virtual std::unique_ptr<Lexer> make_lexer(const Source &source) = 0;
    virtual std::unique_ptr<Parser> make_parser(std::vector<Token> tokens) = 0;
    void set_error_location(const std::string &filename, Span span)
    {
        error_filename_ = filename;
        error_span_ = span;
    }
};
