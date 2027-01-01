// Check the launcher's shader cache decisions without a disc, a GPU or a window.
#define main halo3_launcher_main
#import "launcher.m"
#undef main
#include <assert.h>

static void test_moltenvk(NSString *path)
{
    struct s_shader_pack_file_header_v3_abi6 pack = {};
    pack.base.magic = SHADER_PACK_MAGIC;
    pack.base.version = SHADER_PACK_VERSION_XENOS;
    for (uint32_t abi = XE_ABI_VERSION; abi <= XE_ABI_VERSION_VIEWS; ++abi) {
        pack.base.abi_version = abi;
        pack.base.header_size = abi == XE_ABI_VERSION_BINDLESS ? sizeof(pack) : sizeof(pack.base);
        pack.base.file_size = pack.base.header_size;
        assert([[NSData dataWithBytes:&pack length:pack.base.file_size] writeToFile:path atomically:YES]);
        assert(cached_pack_valid(path) == (abi == moltenvk_abi()));
        assert([[NSData dataWithBytes:&pack length:pack.base.file_size - 1] writeToFile:path atomically:YES]);
        assert(!cached_pack_valid(path));
    }
}

#if defined(__arm64__)
static void test_metal(NSString *pack, NSString *archive)
{
    struct s_shader_pack_file_header_v3 p = {
        .magic = SHADER_PACK_MAGIC, .version = SHADER_PACK_VERSION_XENOS, .abi_version = XE_ABI_VERSION,
        .header_size = sizeof(p), .blob_offset = sizeof(p), .file_size = sizeof(p)
    };
    assert([[NSData dataWithBytes:&p length:sizeof(p)] writeToFile:pack atomically:YES]);
    NSMutableData *data = [NSMutableData dataWithLength:k_msl_header + k_msl_entry + 1];
    struct metal_archive_header *h = data.mutableBytes;
    *h = (struct metal_archive_header){
        .magic = k_msl_magic, .version = k_msl_version, .header_size = k_msl_header, .count = 1,
        .table_offset = k_msl_header, .entry_size = k_msl_entry, .blob_offset = k_msl_header + k_msl_entry,
        .abi = XE_ABI_VERSION, .file_size = data.length, .language = 30000, .revision = k_msl_revision,
        .table_crc = crc32(0, (const Bytef *)h + k_msl_header, k_msl_entry)
    };
    assert(!metal_pair_valid(pack, archive));
    assert([data writeToFile:archive atomically:YES] && metal_pair_valid(pack, archive));
    h->revision--;
    assert([data writeToFile:archive atomically:YES] && !metal_pair_valid(pack, archive));
    h->revision++;
    h->pack_crc++;
    assert([data writeToFile:archive atomically:YES] && !metal_pair_valid(pack, archive));
    h->pack_crc--;
    h->table_crc++;
    assert([data writeToFile:archive atomically:YES] && !metal_pair_valid(pack, archive));
    h->table_crc--;
    data.length--;
    assert([data writeToFile:archive atomically:YES] && !metal_pair_valid(pack, archive));
}
#endif

int main(void)
{
    @autoreleasepool {
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
        NSFileManager *files = NSFileManager.defaultManager;
        assert([files createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:nil]);
        NSString *pack = [root stringByAppendingPathComponent:@"example.pack"];
        test_moltenvk(pack);
#if defined(__arm64__)
        test_metal(pack, [root stringByAppendingPathComponent:@"example.msl.pack"]);
#endif
        assert([files removeItemAtPath:root error:nil]);
    }
    return 0;
}
