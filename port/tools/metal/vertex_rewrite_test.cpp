// Standalone C++17. With a function name, inspect SPIRV-Cross output from stdin.
#include "../../sdk/d3d/metal_vertex_rewrite.h"

#include <cassert>
#include <iostream>
#include <iterator>

namespace {
std::string fixture(const std::string &reg, bool split = false)
{
    std::string msl = R"(constant XeVertexFetch* m_54 [[id(5)]];
vertex probe_out probe(uint gl_VertexIndex [[vertex_id]])
{
    r0 = float4(float(int(gl_VertexIndex) + int(bias)), 0.0, 0.0, 0.0);
    uint _1 = (*spvDescriptorSet0.m_54).element[2u].x & 15u;
    int _2 = int(floor()" + reg + R"(.x));
    uint4 _3 = uint4(0u);
)";
    for (unsigned i = 0; i < 4; ++i) {
        const auto n = std::to_string(i) + "u", size = std::to_string(4 * (i + 1)) + "u";
        msl += "    if (_4 > " + n + ")\n    {\n"
               "        bool _5 = _6 && ((_7 + " + size + ") <= (*spvDescriptorSet0.m_54).stream[_1].z);\n";
        const std::string field = std::string("_3.") + "xyzw"[i];
        const std::string read = "->_m0[_5 ? ((_7 >> 2u) + " + n + ") : 0u]";
        if (split) {
            msl += "        uint _9 = (reinterpret_cast<const device XeWords*>(as_type<ulong>(uint2("
                   "(*spvDescriptorSet0.m_54).stream[_1].xy))))" + read + ";\n"
                   "        " + field + " = _5 ? _9 : 0u;\n";
        } else {
            msl += "        " + field + " = _5 ? _8" + read + " : 0u;\n";
        }
        msl += "    }\n";
    }
    return msl + "}\n";
}
} // namespace

int main(int argc, char **argv)
{
    using metal_vertex_rewrite::rewrite;
    if (argc == 2) {
        const std::string source(std::istreambuf_iterator<char>(std::cin), {});
        const auto fixed = rewrite(source, argv[1]);
        std::cout << fixed.elements << " " << fixed.native_elements << "\n";
        return fixed.source.empty() ? 1 : 0;
    }
    const std::string msl = fixture("r0");
    const auto fixed = rewrite(msl, "probe");
    assert(fixed.elements == 4 && fixed.native_elements == 4);
    assert(fixed.source.find("h3_in.h3_words_2;") != std::string::npos);
    assert(fixed.source.find(msl.substr(msl.find("    if ("), msl.size() - msl.find("    if (") - 2)) != std::string::npos);
    const auto indirect = rewrite(fixture("r1"), "probe");
    assert(indirect.elements == 4 && !indirect.native_elements);
    assert(indirect.source.find("stage_in") == std::string::npos);
    for (const auto *part : {"_3.z", "16u)", "_4 > 0u", "_1].z", "element[2u]"}) {
        std::string broken = msl;
        broken.replace(broken.find(part), 1, "?");
        assert(rewrite(broken, "probe").source.empty());
    }
    assert(rewrite(msl, "absent").source.empty());
    const auto split = fixture("r0", true);
    const auto split_fixed = rewrite(split, "probe");
    assert(split_fixed.elements == fixed.elements && split_fixed.native_elements == fixed.native_elements);
    for (const auto *part : {"uint _9", "_9 : 0u", "stream[_1].xy", "_3.w"}) {
        auto broken = split;
        broken.replace(broken.find(part), 1, "?");
        assert(rewrite(broken, "probe").source.empty());
    }
    std::cout << "Metal vertex rewrite checks passed\n";
}
