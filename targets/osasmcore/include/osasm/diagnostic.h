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
#include "vertex/common/source.h"
#include "vertex/common/diagnostic.h"
#include <iostream>

class OsasmDiagnostic : public Diagnostic
{
public:
    using Diagnostic::Diagnostic;
    void report() override
    {
        // Custom reporting logic for OsasmDiagnostic
        std::cerr << "Error:" << filename() << ":" << span().begin << ":" << span().end << ": " << message() << std::endl;
    }
    void report(const Source &source) override
    {
        const auto [line, column] = source.line_column(span().begin);
        std::cerr << "Error:" << filename() << ':' << line << ':' << column
                  << ": " << message() << '\n';
        const std::size_t begin = span().begin;
        if (begin > source.text.size())
        {
            std::cerr << "Source location is outside the source text\n";
            return;
        }

        std::size_t line_start = 0;
        if (begin > 0)
        {
            const std::size_t previous_newline = source.text.find_last_of("\r\n", begin - 1);
            if (previous_newline != std::string::npos)
            {
                line_start = previous_newline + 1;
            }
        }
        if (span().end < begin || span().end > source.text.size())
        {
            std::cerr << "Source span is invalid\n";
            return;
        }

        std::string marker = source.text.substr(line_start, begin - line_start);
        for (char &ch : marker)
        {
            if (ch != '\t')
            {
                ch = ' ';
            }
        }

        std::size_t line_end = source.text.find_first_of("\r\n", begin);
        if (line_end == std::string::npos)
        {
            line_end = source.text.size();
        }

        const std::size_t end = span().end < line_end ? span().end : line_end;
        const std::size_t width = end > begin ? end - begin : 1;
        marker.append(width, '^');

        std::cerr << source.text.substr(line_start, line_end - line_start) << '\n';
        std::cerr << marker << '\n';
    }
};