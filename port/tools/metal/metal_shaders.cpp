// The packaged app's H3SP -> H3MS converter. Keep the translation options and
// post-processing in sync with shaders.py (the offline Xcode toolchain path).
#include "../../shaders/metal_archive.h"
#include "../../shaders/shader_pack.h"
#include <spirv_msl.hpp>
#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <vector>

using Bytes = std::vector<uint8_t>;

struct Module {
    metal_archive_entry entry{};
    Bytes compressed;
};

static uint32_t checksum(const void *data, size_t size)
{
    return crc32(0, static_cast<const Bytef *>(data), size);
}

static void translate(Module &module, const s_shader_pack_file_module &record, const uint8_t *blob, size_t length)
{
    if (uint64_t(record.blob_offset) + record.compressed_size > length ||
        record.spirv_size < 20 || record.spirv_size % 4)
        throw std::runtime_error("Invalid SPIR-V module size");
    std::vector<uint32_t> words(record.spirv_size / 4);
    uLongf size = record.spirv_size;
    if (uncompress(reinterpret_cast<Bytef *>(words.data()), &size, blob + record.blob_offset,
                   record.compressed_size) != Z_OK || size != record.spirv_size ||
        checksum(words.data(), size) != record.spirv_crc32)
        throw std::runtime_error("Invalid SPIR-V module data");

    using Compiler = spirv_cross::CompilerMSL;
    Compiler compiler(std::move(words));
    const auto entries = compiler.get_entry_points_and_stages();
    if (entries.size() != 1)
        throw std::runtime_error("Expected one shader entry point");
    const auto stage = entries.front().execution_model;
    if (stage == spv::ExecutionModelGeometry || stage == spv::ExecutionModelTessellationControl)
        return; // Handled by the renderer. Keep tessellation evaluation for water.
    if (stage != spv::ExecutionModelVertex && stage != spv::ExecutionModelFragment &&
        stage != spv::ExecutionModelGLCompute && stage != spv::ExecutionModelTessellationEvaluation)
        throw std::runtime_error("Unexpected shader stage");

    auto &e = module.entry;
    e.key = (uint64_t(record.hash_hi) << 32) | record.hash_lo;
    e.stage = stage;
    char name[32];
    snprintf(name, sizeof(name), "h3_module_%016llx", (unsigned long long)e.key);
    compiler.rename_entry_point(entries.front().name, name, stage);
    auto options = compiler.get_msl_options();
    options.set_msl_version(3, 0);
    options.argument_buffers = true;
    options.argument_buffers_tier = Compiler::Options::ArgumentBuffersTier::Tier2; // CLI value 1
    options.enable_decoration_binding = true;
    options.force_active_argument_buffer_resources = true;
    compiler.set_msl_options(options);
    auto source = compiler.compile();
    const std::string attr = "[[clang::optnone]]";
    for (size_t pos = 0; (pos = source.find(attr, pos)) != std::string::npos; )
        source.replace(pos, attr.size(), "inline");
    if (source.empty() || source.size() > UINT32_MAX)
        throw std::runtime_error("Invalid Metal source size");
    e.size = source.size();
    e.crc = checksum(source.data(), e.size);
    uLongf packed = compressBound(e.size);
    module.compressed.resize(packed);
    if (compress2(module.compressed.data(), &packed, reinterpret_cast<const Bytef *>(source.data()), e.size, 6) != Z_OK)
        throw std::runtime_error("Metal source compression failed");
    module.compressed.resize(packed);
    e.compressed_size = packed;
}

static void convert(const char *input, const char *output)
{
    std::ifstream file(input, std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    if (length < (std::streamoff)sizeof(s_shader_pack_file_header_v3) || length > UINT32_MAX)
        throw std::runtime_error("Invalid shader pack size");
    Bytes bytes(length);
    file.seekg(0);
    if (!file.read(reinterpret_cast<char *>(bytes.data()), length))
        throw std::runtime_error("Cannot read shader pack");
    const auto &h = *reinterpret_cast<const s_shader_pack_file_header_v3 *>(bytes.data());
    if (h.magic != SHADER_PACK_MAGIC || h.version != SHADER_PACK_VERSION_XENOS || h.abi_version != XE_ABI_VERSION ||
        h.header_size != sizeof(h) || h.file_size != bytes.size() || h.module_offset < h.header_size ||
        h.module_offset % 4 || h.module_offset + h.module_count * sizeof(s_shader_pack_file_module) > h.blob_offset ||
        uint64_t(h.blob_offset) + h.blob_size != h.file_size ||
        checksum(bytes.data() + h.header_size, h.blob_offset - h.header_size) != h.table_crc32)
        throw std::runtime_error("Invalid ABI 5 shader pack");

    const auto *records = reinterpret_cast<const s_shader_pack_file_module *>(bytes.data() + h.module_offset);
    std::vector<Module> modules;
    for (uint32_t i = 0; i < h.module_count; ++i) {
        Module module;
        translate(module, records[i], bytes.data() + h.blob_offset, h.blob_size);
        if (!module.compressed.empty())
            modules.push_back(std::move(module));
    }
    if (modules.empty())
        throw std::runtime_error("No Metal shaders in pack");
    std::sort(modules.begin(), modules.end(), [](const Module &a, const Module &b) { return a.entry.key < b.entry.key; });
    std::vector<metal_archive_entry> table;
    uint64_t offset = 0;
    for (auto &m : modules) {
        m.entry.offset = offset;
        offset += m.compressed.size();
        table.push_back(m.entry);
    }
    const size_t table_size = table.size() * k_msl_entry;
    if (k_msl_header + table_size + offset > UINT32_MAX)
        throw std::runtime_error("Metal archive too large");
    const auto blob = uint32_t(k_msl_header + table_size);
    const metal_archive_header header = {k_msl_magic, k_msl_version, k_msl_header, uint32_t(table.size()),
        k_msl_header, k_msl_entry, blob, XE_ABI_VERSION, blob + offset, h.table_crc32, checksum(table.data(), table_size),
        30000, k_msl_revision, {}};
    // The launcher publishes the entire staging directory only after successful close.
    std::ofstream out(output, std::ios::binary);
    out.write(reinterpret_cast<const char *>(&header), sizeof(header));
    out.write(reinterpret_cast<const char *>(table.data()), table_size);
    for (const auto &m : modules)
        out.write(reinterpret_cast<const char *>(m.compressed.data()), m.compressed.size());
    out.close();
    if (!out)
        throw std::runtime_error("Cannot write Metal archive");
    printf("Translated %zu Metal shaders.\n", table.size());
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: metal-shaders INPUT.pack OUTPUT.msl.pack\n");
        return 2;
    }
    try {
        convert(argv[1], argv[2]);
        return 0;
    } catch (const std::exception &error) {
        fprintf(stderr, "metal-shaders: %s\n", error.what());
        return 1;
    }
}
