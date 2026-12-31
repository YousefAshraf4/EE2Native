#include "ps2recomp/interpreter_generator.h"
#include "ps2recomp/code_generator.h"
#include "ps2recomp/instructions.h"
#include "ps2recomp/r5900_decoder.h"
#include "ps2recomp/types.h"

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <map>
#include <regex>
#include <vector>

namespace ps2recomp
{
    namespace
    {
        enum Field
        {
            Rs,
            Rt,
            Rd,
            Sa,
            Mask, // xyzw of a VU0 instruction, the low four bits of rs
            Imm,
            FieldCount
        };

        struct Place
        {
            const char *name;
            uint32_t shift, bits;
        };
        constexpr std::array<Place, FieldCount> kPlaces{{{"op_rs", 21u, 5u},
                                                         {"op_rt", 16u, 5u},
                                                         {"op_rd", 11u, 5u},
                                                         {"op_sa", 6u, 5u},
                                                         {"op_mask", 21u, 4u},
                                                         {"op_imm", 0u, 16u}}};
        // Fields that may select a different operation are split first.
        constexpr std::array<Field, 5> kSplitOrder{Sa, Rd, Rt, Mask, Rs};

        // Two sets of operands. Where the same number means the same field in both, the number is that field.
        using Sample = std::array<uint32_t, FieldCount>;
        constexpr std::array<Sample, 2> kSamples{{{17u, 18u, 19u, 21u, 15u, 0xA345u},
                                                  {25u, 26u, 27u, 29u, 6u, 0xB457u}}};

        const std::string kUnknown = "?";

        class Generator
        {
        public:
            Generator() : m_code(m_symbols, m_sections)
            {
                m_code.m_emitInstructionComments = false;
                m_code.m_emitVuFlags = true;
            }

            std::string run()
            {
                m_out = "// Written by ps2_interpreter_gen from the recompiler's own translation. Do not edit.\n"
                        "switch (raw >> 26)\n{\n";
                for (uint32_t op = 0u; op < 64u; ++op)
                {
                    const uint32_t base = op << 26;
                    switch (op)
                    {
                    case OPCODE_J:
                    case OPCODE_JAL:
                    case OPCODE_BEQ:
                    case OPCODE_BNE:
                    case OPCODE_BLEZ:
                    case OPCODE_BGTZ:
                    case OPCODE_BEQL:
                    case OPCODE_BNEL:
                    case OPCODE_BLEZL:
                    case OPCODE_BGTZL:
                        break; // the interpreter's own loop does these
                    case OPCODE_SPECIAL:
                        table(op, "raw & 63u", base, 0u, 64u, {Rs, Rt, Rd, Sa});
                        break;
                    case OPCODE_REGIMM:
                        table(op, "op_rt", base, 16u, 32u, {Rs, Imm});
                        break;
                    case OPCODE_COP0:
                        open(op, "op_rs");
                        for (const uint32_t move : {0u, 4u}) // each register has its own rules
                            table(move, "op_rd", base | (move << 21), 11u, 32u, {Rt});
                        table(16u, "raw & 63u", base | (16u << 21), 0u, 64u, {});
                        close();
                        break;
                    case OPCODE_COP1:
                        open(op, "op_rs");
                        for (const uint32_t move : {0u, 4u})
                            leaf(move, base | (move << 21), {Rt, Rd});
                        for (const uint32_t move : {2u, 6u}) // so has each control register
                            table(move, "op_rd", base | (move << 21), 11u, 32u, {Rt});
                        for (const uint32_t format : {16u, 20u})
                            table(format, "raw & 63u", base | (format << 21), 0u, 64u, {Rt, Rd, Sa});
                        close();
                        break;
                    case OPCODE_COP2:
                        cop2(op, base);
                        break;
                    case OPCODE_MMI:
                        mmi(op, base);
                        break;
                    default:
                        leaf(op, base, {Rs, Rt, Imm});
                        break;
                    }
                }
                m_out += "default:\n    known = false;\n}\n";
                return m_out;
            }

        private:
            using Fields = std::vector<Field>;

            void open(uint32_t value, const std::string &selector)
            {
                m_out += fmt::format("case {}:\nswitch ({})\n{{\n", value, selector);
            }

            void close()
            {
                m_out += "default:\n    known = false;\n}\nbreak;\n";
            }

            void table(uint32_t value, const std::string &selector, uint32_t base, uint32_t shift, uint32_t count,
                       const Fields &fields)
            {
                open(value, selector);
                for (uint32_t i = 0u; i < count; ++i)
                    if (!controlsFlow(base | (i << shift)))
                        leaf(i, base | (i << shift), fields);
                close();
            }

            // Left to the interpreter's own loop, like the branches.
            static bool controlsFlow(uint32_t raw)
            {
                const uint32_t function = raw & 63u;
                if ((raw >> 26) == OPCODE_SPECIAL)
                    return function == SPECIAL_JR || function == SPECIAL_JALR || function == SPECIAL_SYSCALL ||
                           function == SPECIAL_BREAK;
                return (raw >> 26) == OPCODE_COP0 && function == COP0_CO_ERET;
            }

            void cop2(uint32_t op, uint32_t base)
            {
                open(op, "op_rs");
                for (const uint32_t move : {1u, 2u, 5u, 6u})
                    leaf(move, base | (move << 21), {Rt, Rd});
                m_out += "default:\nif (op_rs < 16u)\n{\n    known = false;\n    break;\n}\n"
                         "if ((raw & 60u) != 60u)\nswitch (raw & 63u)\n{\n";
                for (uint32_t f = 0u; f < 60u; ++f)
                    if (f != VU0_S1_VCALLMS) // its operand is 15 bits wide; the interpreter's loop does it
                        leaf(f, base | (16u << 21) | f, {Rt, Rd, Sa, Mask});
                m_out += "default:\n    known = false;\n}\nelse\nswitch ((op_sa << 2) | (raw & 3u))\n{\n";
                for (uint32_t f = 0u; f < 128u; ++f)
                    leaf(f, base | (16u << 21) | ((f >> 2) << 6) | 60u | (f & 3u), {Rt, Rd, Mask});
                m_out += "default:\n    known = false;\n}\n}\nbreak;\n";
            }

            void mmi(uint32_t op, uint32_t base)
            {
                open(op, "raw & 63u");
                for (uint32_t f = 0u; f < 64u; ++f)
                {
                    if (f == MMI_MMI0 || f == MMI_MMI1 || f == MMI_MMI2 || f == MMI_MMI3 || f == MMI_PMFHL || f == MMI_PMTHL)
                        table(f, "op_sa", base | f, 6u, 32u, {Rs, Rt, Rd});
                    else
                        leaf(f, base | f, {Rs, Rt, Rd, Sa});
                }
                close();
            }

            std::string translate(uint32_t base, const Fields &fields, const Sample &sample)
            {
                uint32_t raw = base;
                for (const Field field : fields)
                    raw |= sample[field] << kPlaces[field].shift;
                const std::string code = m_code.translateInstruction(m_decoder.decodeInstruction(0u, raw, false));
                if (code.starts_with("throw std::runtime_error"))
                    return kUnknown; // to the recompiler too
                static const std::regex comment(R"(//[^\n]*)");
                return std::regex_replace(code, comment, "");
            }

            // The translation with every operand of this sample replaced by the name of its field.
            static std::string named(const std::string &code, const Fields &fields, const Sample &sample, bool maskNumbers)
            {
                std::string text = code;
                const bool vector = std::find(fields.begin(), fields.end(), Mask) != fields.end();
                if (vector)
                {
                    const uint32_t m = sample[Mask];
                    const auto lane = [m](uint32_t bit)
                    { return (m & bit) ? "-1" : "0"; };
                    const std::string literal = fmt::format("_mm_set_epi32({}, {}, {}, {})", lane(1u), lane(2u), lane(4u), lane(8u));
                    for (size_t at = 0; (at = text.find(literal, at)) != std::string::npos;)
                        text.replace(at, literal.size(), "kLanes[op_mask]");
                }
                std::map<std::string, std::string> names;
                for (const Field field : fields)
                {
                    if (field == Imm)
                    {
                        names[std::to_string(sample[Imm])] = "op_imm";
                        names[std::to_string(0xFFFF0000u | sample[Imm])] = "op_simm";
                    }
                    else if (field != Mask || maskNumbers)
                    {
                        names[std::to_string(sample[field])] = kPlaces[field].name;
                    }
                }
                static const std::regex number(R"(\b\d+u?\b)");
                std::string result;
                auto from = text.cbegin();
                for (std::sregex_iterator it(text.begin(), text.end(), number), end; it != end; ++it)
                {
                    std::string digits = it->str();
                    result.append(from, text.cbegin() + it->position());
                    from = text.cbegin() + it->position() + it->length();
                    const std::string whole = digits;
                    if (digits.back() == 'u')
                        digits.pop_back();
                    const auto name = names.find(digits);
                    result += name == names.end() ? whole : name->second;
                }
                result.append(from, text.cend());
                return result;
            }

            void leaf(uint32_t value, uint32_t base, Fields fields)
            {
                const std::string first = translate(base, fields, kSamples[0]);
                const std::string second = translate(base, fields, kSamples[1]);
                if (first == kUnknown && second == kUnknown)
                    return;
                if (fields.empty())
                {
                    emit(value, first);
                    return;
                }
                for (const bool maskNumbers : {true, false})
                {
                    const std::string text = named(first, fields, kSamples[0], maskNumbers);
                    if (text == named(second, fields, kSamples[1], maskNumbers))
                    {
                        emit(value, text);
                        return;
                    }
                }
                const auto split = std::find_if(kSplitOrder.begin(), kSplitOrder.end(), [&](Field field)
                                                { return std::find(fields.begin(), fields.end(), field) != fields.end(); });
                // Try the cheapest split: the one field whose choice makes the rest agree.
                Field chosen = *split;
                for (const Field field : kSplitOrder)
                {
                    if (std::find(fields.begin(), fields.end(), field) != fields.end() && agrees(base, fields, field))
                    {
                        chosen = field;
                        break;
                    }
                }
                Fields rest;
                std::copy_if(fields.begin(), fields.end(), std::back_inserter(rest), [&](Field f)
                             { return f != chosen; });
                open(value, kPlaces[chosen].name);
                for (uint32_t i = 0u; i < (1u << kPlaces[chosen].bits); ++i)
                    leaf(i, base | (i << kPlaces[chosen].shift), rest);
                close();
            }

            bool agrees(uint32_t base, const Fields &fields, Field field)
            {
                Fields rest;
                std::copy_if(fields.begin(), fields.end(), std::back_inserter(rest), [&](Field f)
                             { return f != field; });
                for (uint32_t i = 0u; i < (1u << kPlaces[field].bits); ++i)
                {
                    const uint32_t fixed = base | (i << kPlaces[field].shift);
                    const std::string a = named(translate(fixed, rest, kSamples[0]), rest, kSamples[0], true);
                    if (a != named(translate(fixed, rest, kSamples[1]), rest, kSamples[1], true))
                        return false;
                }
                return true;
            }

            void emit(uint32_t value, std::string text)
            {
                // Integer registers of VU0: there are 16, whatever a damaged instruction says.
                static const std::regex integers(R"(ctx->vi\[(op_r[std]|op_sa)\])");
                text = std::regex_replace(text, integers, "ctx->vi[$1 & 15u]");
                // The performance registers are chosen by the end of the instruction, which the samples leave empty.
                static const std::regex performance(R"((read|write)Performance\(\d+)");
                text = std::regex_replace(text, performance, "$1Performance(op_imm");
                m_out += fmt::format("case {}:\n    {}\n    break;\n", value, text);
            }

            std::vector<Symbol> m_symbols;
            std::vector<Section> m_sections;
            CodeGenerator m_code;
            R5900Decoder m_decoder;
            std::string m_out;
        };
    }

    std::string generateInterpreterOps()
    {
        return Generator().run();
    }
}
