#pragma once

// Match SPIRV-Cross output structurally. Any incomplete fetch keeps the generic shader.
#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <unordered_map>

namespace metal_vertex_rewrite {
constexpr uint32_t k_max_elements = 32;
namespace {

constexpr uint32_t k_first_constant = 64, k_constants_per_element = 8;
constexpr size_t k_function_indent = 4;
enum : uint32_t { k_constant_element, k_constant_unpack, k_constant_denominator, k_constant_stride, k_constant_native,
                k_constant_gaps };

constexpr int k_no_element = -1;

struct FetchSite {
    int element = k_no_element;
    std::string stream;
    bool guarded = false;
    bool reads_vertex_index = false;
};

struct FetchRewriter {
    std::string fetch, output;
    std::unordered_map<std::string, uint32_t> stream_elements;
    std::unordered_map<std::string, std::string> runtime_swizzles;
    std::set<std::string> vertex_index_registers;
    std::string previous_line;
    FetchSite site;
    uint32_t elements = 0, native_elements = 0, sites = 0, guards = 0;
    bool in_loop_code = false, is_supported = true;

    void rewrite_line(const std::string &line);
    void open_site(const std::string &line);
    void read_site_index(const std::string &line);
    void track_registers(const std::string &line);
    void track_swizzles(const std::string &line);
    bool write_word_guards(const std::string &source, size_t &start);
    void write_guard(const std::string &line);
    void write_fixed(const std::string &line);
    std::string with_runtime_constants(std::string line) const;
    std::string fixed_operand(const std::string &member, const std::string &index);
};

bool starts_with(const std::string &text, const char *prefix) { return text.rfind(prefix, 0) == 0; }

std::string trimmed(const std::string &line)
{
    const size_t start = line.find_first_not_of(' ');
    return start == std::string::npos ? std::string() : line.substr(start);
}

std::string between(const std::string &text, const std::string &before, const std::string &after)
{
    const size_t start = text.find(before);
    if (start == std::string::npos)
        return {};
    const size_t from = start + before.size(), end = text.find(after, from);
    return end == std::string::npos ? std::string() : text.substr(from, end - from);
}

std::string fetch_expression(const std::string &source)
{
    const std::string member = between(source, "constant XeVertexFetch* ", " [[id(");
    return member.empty() ? std::string() : "(*spvDescriptorSet0." + member + ")";
}

int literal_element(const std::string &digits)
{
    const bool is_literal = !digits.empty() && digits.size() <= 2 &&
                            digits.find_first_not_of("0123456789") == std::string::npos;
    const int element = is_literal ? std::stoi(digits) : k_no_element;
    return element < (int)k_max_elements ? element : k_no_element;
}

std::string constant_name(const char *kind, uint32_t element)
{
    return "h3_" + std::string(kind) + "_" + std::to_string(element);
}

uint32_t constant_index(uint32_t element, uint32_t kind)
{
    return k_first_constant + element * k_constants_per_element + kind;
}

std::string constant_declaration(const char *type, const char *kind, uint32_t element, uint32_t index)
{
    return "constant " + std::string(type) + " " + constant_name(kind, element) + " [[function_constant(" +
           std::to_string(constant_index(element, index)) + ")]];\n";
}

std::string layout_declarations(const FetchRewriter &rewriter)
{
    std::string constants, attributes;
    for (uint32_t k = 0; k < k_max_elements; k++) {
        if ((rewriter.elements & (1u << k)) == 0)
            continue;
        constants += constant_declaration("uint4", "element", k, k_constant_element);
        constants += constant_declaration("uint4", "unpack", k, k_constant_unpack);
        constants += constant_declaration("float4", "denominator", k, k_constant_denominator);
        constants += constant_declaration("uint", "stride_endian", k, k_constant_stride);
        constants += constant_declaration("bool", "gaps", k, k_constant_gaps);
        if ((rewriter.native_elements & (1u << k)) == 0)
            continue;
        constants += constant_declaration("bool", "native", k, k_constant_native);
        attributes += "    uint4 " + constant_name("words", k) + " [[attribute(" + std::to_string(k) +
                      "), function_constant(" + constant_name("native", k) + ")]];\n";
    }
    if (attributes.empty())
        return constants;
    return constants + "\nstruct H3VertexWords\n{\n" + attributes + "};\n";
}

struct RewrittenSource {
    std::string source;
    uint32_t elements = 0, native_elements = 0;
};

RewrittenSource rewrite(const std::string &source, const std::string &name)
{
    const std::string signature = "vertex " + name + "_out " + name + "(";
    const size_t entry = source.find("\n" + signature);
    FetchRewriter rewriter;
    rewriter.fetch = fetch_expression(source);
    if (entry == std::string::npos || rewriter.fetch.empty())
        return {};
    for (size_t start = entry + 1; start < source.size();) {
        if (rewriter.write_word_guards(source, start))
            continue;
        const size_t end = std::min(source.find('\n', start), source.size());
        rewriter.rewrite_line(source.substr(start, end - start));
        start = end + 1;
    }
    std::string body = rewriter.output;
    const bool complete = rewriter.is_supported && rewriter.sites != 0 && rewriter.guards == rewriter.sites &&
                          source.substr(0, entry).find(rewriter.fetch) == std::string::npos;
    if (!complete)
        return {};
    if (rewriter.native_elements != 0)
        body.insert(signature.size(), "H3VertexWords h3_in [[stage_in]], ");
    RewrittenSource fixed;
    fixed.source = source.substr(0, entry + 1) + layout_declarations(rewriter) + "\n" + body;
    fixed.elements = rewriter.elements;
    fixed.native_elements = rewriter.native_elements;
    return fixed;
}

void FetchRewriter::rewrite_line(const std::string &line)
{
    open_site(line);
    read_site_index(line);
    track_registers(line);
    track_swizzles(line);
    write_guard(line);
    write_fixed(line);
    previous_line = line;
}

void FetchRewriter::open_site(const std::string &line)
{
    const std::string stream = between(line, "uint ", " = " + fetch + ".element[");
    const std::string element = between(line, " = " + fetch + ".element[", "u].x & 15u;");
    if (stream.empty() || element.empty())
        return;
    site = {};
    site.element = literal_element(element);
    if (site.element == k_no_element || site.element >= 31) {
        is_supported = false;
        return;
    }
    site.stream = stream;
    stream_elements[stream] = (uint32_t)site.element;
    elements |= 1u << site.element;
    sites++;
}

void FetchRewriter::read_site_index(const std::string &line)
{
    const std::string index = between(line, " = int(floor(", "));");
    if (index.empty() || index.size() < 3 || index.substr(index.size() - 2) != ".x")
        return;
    site.reads_vertex_index = !in_loop_code && vertex_index_registers.count(index.substr(0, index.size() - 2)) != 0;
}

void FetchRewriter::track_registers(const std::string &line)
{
    const std::string statement = trimmed(line);
    if (starts_with(statement, "for (") || starts_with(statement, "while (") || statement == "do")
        in_loop_code = true;
    const size_t assignment = statement.find(" = ");
    if (assignment == std::string::npos || statement[0] != 'r')
        return;
    const size_t name_end = statement.find_first_of(".[ ");
    const std::string target = statement.substr(0, name_end), value = statement.substr(assignment + 3);
    if (statement[name_end] == '.' && statement.substr(name_end, assignment - name_end).find('x') == std::string::npos)
        return;
    const bool always_runs = line.size() - statement.size() == k_function_indent;
    const std::string copied = between(value, "float4(", ".x, ");
    const bool copies_index = starts_with(value, "float4(") && vertex_index_registers.count(copied) != 0;
    const bool loads_index = starts_with(value, "float4(float(int(gl_VertexIndex) + int(");
    const bool keeps_index = copies_index && copied == target;
    if ((loads_index && always_runs) || keeps_index || (copies_index && always_runs))
        vertex_index_registers.insert(target);
    else
        vertex_index_registers.erase(target);
}

void FetchRewriter::track_swizzles(const std::string &line)
{
    const std::string selector = between(line, "uint ", " = extract_bits(" + fetch + ".element[");
    if (!selector.empty())
        runtime_swizzles[selector] = line.substr(line.find("extract_bits("), line.rfind(';') - line.find("extract_bits("));
}

// ABI 5 emits four separately guarded reads. Only replace an entire consecutive group,
// keeping both the original bounds checks and zero fill for the non-native case.
bool FetchRewriter::write_word_guards(const std::string &source, size_t &start)
{
    if (site.element == k_no_element || site.guarded || previous_line.find(" = uint4(0u);") == std::string::npos)
        return false;
    const std::string words = between(previous_line, "uint4 ", " = uint4(0u);");
    if (words.empty() || words.find_first_not_of("_0123456789") != std::string::npos)
        return false;
    // Some SPIRV-Cross versions read each word into a temporary before zero filling.
    std::string lines[24];
    size_t pos = start, stride = 5;
    for (size_t i = 0; i < 4 * stride; ++i) {
        const size_t end = source.find('\n', pos);
        if (end == std::string::npos)
            return false;
        lines[i] = trimmed(source.substr(pos, end - pos));
        if (i == 3 && starts_with(lines[i], "uint "))
            stride = 6;
        pos = end + 1;
    }
    const std::string count = between(lines[0], "if (", " > ");
    const std::string valid = between(lines[2], " = ", " && ((");
    const std::string address = between(lines[2], " && ((", " + ");
    const std::string buffer = stride == 5 ? between(lines[3], " ? ", "->_m0[")
        : "(reinterpret_cast<const device XeWords*>(as_type<ulong>(uint2(" + fetch + ".stream[" + site.stream + "].xy))))";
    if (count.empty() || valid.empty() || address.empty() || buffer.empty())
        return false;
    for (unsigned i = 0; i != 4; ++i) {
        const std::string *p = lines + i * stride;
        const std::string test = between(p[2], "bool ", " = "), n = std::to_string(i) + "u";
        if (test.empty() || p[0] != "if (" + count + " > " + n + ")" || p[1] != "{" || p[stride - 1] != "}" ||
            p[2] != "bool " + test + " = " + valid + " && ((" + address + " + " + std::to_string(4 * (i + 1)) +
                    "u) <= " + fetch + ".stream[" + site.stream + "].z);")
            return false;
        std::string value = buffer + "->_m0[" + test + " ? ((" + address + " >> 2u) + " + n + ") : 0u]";
        if (stride == 6) {
            const std::string temp = between(p[3], "uint ", " = ");
            if (temp.empty() || temp.find_first_not_of("_0123456789") != std::string::npos ||
                p[3] != "uint " + temp + " = " + value + ";")
                return false;
            value = temp;
        }
        if (p[stride - 2] != words + "." + "xyzw"[i] + " = " + test + " ? " + value + " : 0u;")
            return false;
    }
    site.guarded = true;
    ++guards;
    const std::string indent(previous_line.find_first_not_of(' '), ' ');
    if (site.reads_vertex_index) {
        native_elements |= 1u << site.element;
        output += indent + "if (" + constant_name("native", site.element) + ")\n" +
                  indent + "    " + words + " = h3_in." + constant_name("words", site.element) + ";\n" +
                  indent + "else\n" + indent + "{\n";
    }
    output.append(source, start, pos - start);
    if (site.reads_vertex_index)
        output += indent + "}\n";
    start = pos;
    previous_line.clear();
    return true;
}

void FetchRewriter::write_guard(const std::string &line)
{
    const std::string statement = trimmed(line), words = between(previous_line, "uint4 ", ";");
    if (site.element == k_no_element || !starts_with(statement, "if (_") ||
        statement.find(" <= " + fetch + ".stream[") == std::string::npos)
        return;
    if (site.guarded || words.empty() || words.find_first_not_of("_0123456789") != std::string::npos) {
        is_supported = false;
        return;
    }
    site.guarded = true;
    guards++;
    if (!site.reads_vertex_index || words.empty())
        return;
    const std::string indent(line.size() - statement.size(), ' ');
    native_elements |= 1u << site.element;
    output += indent + "if (" + constant_name("native", (uint32_t)site.element) + ")\n" + indent + "{\n" + indent +
              "    " + words + " = h3_in." + constant_name("words", (uint32_t)site.element) + ";\n" + indent + "}\n" +
              indent + "else\n";
}

void FetchRewriter::write_fixed(const std::string &line)
{
    size_t copied = 0;
    for (size_t at = line.find(fetch + "."); at != std::string::npos; at = line.find(fetch + ".", at + 1)) {
        const size_t member = at + fetch.size() + 1, open = line.find('[', member), close = line.find(']', open);
        const std::string operand = fixed_operand(line.substr(member, open - member),
                                                  line.substr(open + 1, close - open - 1));
        const bool is_stream = line.compare(member, 6, "stream") == 0;
        if (operand.empty() || (is_stream && line.compare(close + 1, 2, ".w") != 0))
            continue;
        output += line.substr(copied, at - copied) + operand;
        copied = close + (is_stream ? 3 : 1);
    }
    output += with_runtime_constants(line.substr(copied)) + "\n";
}

std::string FetchRewriter::with_runtime_constants(std::string line) const
{
    const std::string test = " == 5u)";
    for (size_t at = line.find(test); at != std::string::npos; at = line.find(test, at + 1)) {
        const size_t open = line.rfind('(', at);
        const auto found = runtime_swizzles.find(line.substr(open + 1, at - open - 1));
        if (found == runtime_swizzles.end())
            continue;
        line.replace(open + 1, at - open - 1, found->second);
        at = open + 1 + found->second.size();
    }
    return line;
}

std::string FetchRewriter::fixed_operand(const std::string &member, const std::string &index)
{
    if (member == "stream") {
        const auto found = stream_elements.find(index);
        is_supported &= found != stream_elements.end();
        return is_supported ? constant_name("stride_endian", found->second) : std::string();
    }
    const int element = !index.empty() && index.back() == 'u' ? literal_element(index.substr(0, index.size() - 1))
                                                              : k_no_element;
    if (element == k_no_element) {
        is_supported = false;
        return {};
    }
    const uint32_t k = (uint32_t)element;
    const std::string constant = constant_name(member.c_str(), k);
    if (member != "unpack") {
        if (member != "element" && member != "denominator")
            is_supported = false;
        return constant;
    }
    return "uint4(" + constant + ".xyz, " + constant_name("gaps", k) + " ? " + fetch + ".unpack[" + index + "].w : " +
           constant + ".w)";
}

} // namespace
} // namespace metal_vertex_rewrite
