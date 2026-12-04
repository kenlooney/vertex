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

#include "osasm/assembler.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace
{
bool same_path(const std::filesystem::path &left, const std::filesystem::path &right)
{
    std::error_code error;
    if (std::filesystem::equivalent(left, right, error))
    {
        return true;
    }
    const auto resolved_left = std::filesystem::weakly_canonical(left, error);
    if (error)
    {
        return false;
    }
    const auto resolved_right = std::filesystem::weakly_canonical(right, error);
    return !error && resolved_left == resolved_right;
}

void write_csv_field(std::ostream &output, std::string_view field)
{
    if (field.find_first_of(",\"\r\n") == std::string_view::npos)
    {
        output << field;
        return;
    }
    output.put('"');
    for (const char ch : field)
    {
        if (ch == '"')
        {
            output.put('"');
        }
        output.put(ch);
    }
    output.put('"');
}

bool write_debug_records(std::ostream &output, const DebugMap &map, const Source &main_source,
                         std::string &error)
{
    output << "kind,address,length,name,file,line,column\n";
    std::unordered_map<std::string, Source> included_sources;
    const auto write_record = [&](std::string_view kind, std::size_t offset,
                                  std::size_t length, std::string_view name,
                                  const std::string &filename, Span span)
    {
        if (offset > std::numeric_limits<std::uint64_t>::max() - map.origin)
        {
            error = "Debug map address is out of range";
            return false;
        }
        const auto address = map.origin + offset;
        const Source *source = &main_source;
        if (filename != main_source.path)
        {
            const auto [entry, inserted] = included_sources.try_emplace(filename);
            if (inserted)
            {
                if (!Source::load(filename, entry->second))
                {
                    error = "Could not read source for debug map: " + filename;
                    return false;
                }
            }
            source = &entry->second;
        }
        const auto [line, column] = source->line_column(span.begin);
        output << kind << ',' << address << ',' << length << ',';
        write_csv_field(output, name);
        output << ',';
        write_csv_field(output, filename);
        output << ',' << line << ',' << column << '\n';
        return true;
    };

    for (const auto &range : map.byte_ranges)
    {
        if (!write_record("bytes", range.offset, range.length, "", range.filename, range.source_span))
        {
            return false;
        }
    }
    for (const auto &symbol : map.symbols)
    {
        if (!write_record("symbol", symbol.offset, 0, symbol.name, symbol.filename, symbol.definition_span))
        {
            return false;
        }
    }
    if (!output)
    {
        error = "Failed to write debug records";
        return false;
    }
    return true;
}
}

std::unique_ptr<OptionResult> OsasmAssembler::assemble(
    const Source &source,
    const Options &options)
{
    const auto *inputOption =
        dynamic_cast<const StringOption *>(options.find("input"));
    const auto *outputOption =
        dynamic_cast<const StringOption *>(options.find("output"));
    const auto *formatOption =
        dynamic_cast<const StringOption *>(options.find("format"));
    const auto *debugMapOption =
        dynamic_cast<const StringOption *>(options.find("debug-map"));

    auto result = std::make_unique<OsasmAssembleOptionResult>(
        inputOption ? inputOption->value() : "",
        outputOption ? outputOption->value() : "",
        formatOption ? formatOption->value() : "");
    result->set(false);

    if (!inputOption || !outputOption)
    {
        OsasmDiagnostic diag(
            "<unknown>",
            "Missing input or output option",
            Span{0, 0});
        diag.report();
        return result;
    }

    if (!grammar())
    {
        OsasmDiagnostic diag(
            source.path,
            "No grammar configured",
            Span{0, 0});
        diag.report();
        return result;
    }

    grammar()->set_source(source);
    std::vector<std::unique_ptr<Statement>> statements;
    std::string error;

    if (!grammar()->parse_statements(statements, error))
    {
        OsasmDiagnostic diag(source.path, error, Span{0, 0});
        diag.report();
        return result;
    }

    const auto &output_path = outputOption->value();
    for (const auto &source_path : grammar()->source_paths())
    {
        if (same_path(output_path, source_path))
        {
            OsasmDiagnostic diag(output_path, "Binary output path conflicts with source file: " + source_path,
                                 Span{0, 0});
            diag.report();
            return result;
        }
        if (debugMapOption && same_path(debugMapOption->value(), source_path))
        {
            OsasmDiagnostic diag(debugMapOption->value(), "Debug map path conflicts with source file: " + source_path,
                                 Span{0, 0});
            diag.report();
            return result;
        }
    }

    const auto report_grammar_error = [&]()
    {
        // Move the code from `const auto &error_filename` through
        // the final `else { diag.report(); }` here.
        const auto &error_filename = grammar()->error_filename();
        const auto &filename = error_filename.empty() ? source.path : error_filename;
        OsasmDiagnostic diag(filename, error, grammar()->error_span());

        Source included_source;
        if (error_filename.empty())
        {
            diag.report();
        }
        else if (filename == source.path)
        {
            diag.report(source);
        }
        else if (Source::load(filename, included_source))
        {
            diag.report(included_source);
        }
        else
        {
            diag.report();
        }
    };
    if (!grammar()->analyze(statements, error))
    {
        report_grammar_error();
        return result;
    }

    std::vector<std::uint8_t> output;

    if (!cpu())
    {
        OsasmDiagnostic diag(source.path, "No CPU configured", Span{0, 0});
        diag.report();
        return result;
    }

    std::string selectedFormat = grammar()->format();
    if (formatOption)
    {
        if (formatOption->value().empty() ||
            (!selectedFormat.empty() && selectedFormat != formatOption->value()))
        {
            OsasmDiagnostic diag(source.path, "Empty or conflicting output format option", Span{0, 0});
            diag.report();
            return result;
        }
        selectedFormat = formatOption->value();
    }
    if (selectedFormat.empty())
    {
        selectedFormat = "raw";
    }

    if (selectedFormat != "raw")
    {
        OsasmDiagnostic diag(source.path, "Unsupported output format: " + selectedFormat, Span{0, 0});
        diag.report();
        return result;
    }

    DebugMap debug_map;
    if (!grammar()->collect_bytes(statements, output, *cpu(), error, debugMapOption ? &debug_map : nullptr))
    {
        report_grammar_error();
        return result;
    }

    std::ostringstream debug_csv;
    if (debugMapOption)
    {
        const auto &map_path = debugMapOption->value();
        if (map_path.empty() || same_path(map_path, output_path))
        {
            OsasmDiagnostic diag(map_path, "Debug map requires a distinct output path", Span{0, 0});
            diag.report();
            return result;
        }
        if (!write_debug_records(debug_csv, debug_map, source, error))
        {
            OsasmDiagnostic diag(map_path, error, Span{0, 0});
            diag.report();
            return result;
        }
    }

    if (output.size() > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max()))
    {
        OsasmDiagnostic diag(outputOption->value(), "Output is too large to write", Span{0, 0});
        diag.report();
        return result;
    }

    std::ofstream file(output_path, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        OsasmDiagnostic diag(outputOption->value(), "Failed to open output file", Span{0, 0});
        diag.report();
        return result;
    }
    if (!output.empty())
    {
        file.write(reinterpret_cast<const char *>(output.data()),
                   static_cast<std::streamsize>(output.size()));
    }
    if (!file)
    {
        OsasmDiagnostic diag(outputOption->value(), "Failed to write output file", Span{0, 0});
        diag.report();
        return result;
    }
    file.close();
    if (!file)
    {
        OsasmDiagnostic diag(outputOption->value(), "Failed to close output file", Span{0, 0});
        diag.report();
        return result;
    }

    if (debugMapOption)
    {
        const auto &map_path = debugMapOption->value();
        // Recheck after creating the binary so the filesystem can identify aliases.
        if (same_path(map_path, output_path))
        {
            OsasmDiagnostic diag(map_path, "Debug map requires a distinct output path", Span{0, 0});
            diag.report();
            return result;
        }
        std::ofstream map_file(map_path, std::ios::binary | std::ios::trunc);
        if (!map_file)
        {
            OsasmDiagnostic diag(map_path, "Failed to open debug map", Span{0, 0});
            diag.report();
            return result;
        }
        map_file << debug_csv.str();
        map_file.close();
        if (!map_file)
        {
            OsasmDiagnostic diag(map_path, "Failed to write debug map", Span{0, 0});
            diag.report();
            return result;
        }
    }

    result = std::make_unique<OsasmAssembleOptionResult>(
        inputOption->value(), outputOption->value(), selectedFormat);
    result->set(true);
    return result;
}
