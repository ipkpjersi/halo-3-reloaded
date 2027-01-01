// Win64 CPU test. web_cache.py builds the downloader methods with the game's
// headers and flags. Simulate cache completions without disk or network I/O.
#define NOD3D
#include <xtl.h>
#include "cseries/cseries.h"
#include "networking/logic/storage/network_storage_cache.h"
#include "networking/logic/storage/network_storage_manifest.h"
#include "networking/online/online_service_record.h"
#include "cache/critical_sections_types.h"

using Entry = s_network_storage_cache_entry;
using Downloader = c_http_buffer_downloader;
c_network_storage_cache g_network_storage_cache = {true, 1, 0};
static c_network_storage_manifest manifest;
static int failures, downloads, removed;

void internal_critical_section_enter(long) {}
void internal_critical_section_leave(long) {}
static void web_cache_failure(const c_url_string &, const char *) { ++failures; }
static bool game_in_progress() { return true; }
static float network_http_buffer_downloader_random_scale() { return 1; }
static void online_url_make_cache_key(const c_url_string *, s_network_storage_cache_key *) {}
c_network_storage_manifest *network_storage_manifest_get() { return &manifest; }
c_network_storage_manifest::e_entry_state c_network_storage_manifest::get_entry_state(const s_network_storage_cache_key *)
{ return _entry_state_tracked; }
bool network_storage_manifest_get_hash(c_network_storage_manifest *, const s_network_storage_cache_key *,
                                       s_network_http_request_hash *) { return true; }
bool c_network_storage_cache::contains(const s_network_storage_cache_key *, const s_network_http_request_hash *)
{ return true; }
bool c_network_storage_cache::begin_get_buffer(const s_network_storage_cache_key *, const s_network_http_request_hash *,
                                              char *, long, long *, long *) { return false; }
bool c_network_storage_cache::remove(const s_network_storage_cache_key *) { ++removed; return true; }
void c_network_storage_cache::cancel_io_internal(long) {}
void c_network_storage_cache::cancel_io_by_cookie(long) {}
c_http_post_source::c_http_post_source() {}
Downloader::c_http_buffer_downloader(char *bytes, long capacity)
    : m_use_specified_hash(false), m_internal_status(_internal_status_none), m_download_buffer(bytes),
      m_download_buffer_length(capacity), m_download_buffer_count(0), m_automatic_retry_mode(_automatic_retry_mode_none),
      m_next_retry_milliseconds(-1), m_attempt_index(0) {}
void Downloader::reset() {}
bool Downloader::does_cache_entry_need_to_be_updated(const s_network_storage_cache_key *) { return false; }
void Downloader::update_download() { ++downloads; }

#include "web_cache.inl"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
int main()
{
    char payload[32] = "playlist";
    Downloader d(payload, sizeof(payload));
    d.m_url.m_url_string.m_string[0] = '/';
    d.m_url.m_cachable_type = c_url_string::_cachable_type_on_success;
    const char *data = nullptr;
    long length = 0;
    auto &entries = g_network_storage_cache.m_storage.entries;
    for (unsigned i = 0; i < NUMBEROF(entries); ++i)
    {
        Entry &entry = entries[i];
        entry.memory_token = i + 1;
        entry.file_size = 8;
        entry.io_success.value = 1;
        d.m_cache_task_token = entry.memory_token;
        d.m_internal_status = Downloader::_internal_status_cache_submitting;
        d.m_download_buffer_count = entry.file_size;
        entry.state = Entry::_state_writing;
        CHECK(d.get_data(&data, &length) == _http_download_status_succeeded && d.is_submitting_to_cache());
        CHECK(data == payload && length == 8);
        entry.state = Entry::_state_ready;
        CHECK(d.get_data(&data, &length) == _http_download_status_succeeded && !d.is_submitting_to_cache());

        d.m_cache_task_token = entry.memory_token;
        d.m_internal_status = Downloader::_internal_status_cache_retrieving;
        d.m_download_buffer_count = 4096;
        entry.state = Entry::_state_reading;
        CHECK(d.get_data(&data, &length) == _http_download_status_pending);
        entry.state = Entry::_state_ready;
        CHECK(d.get_data(&data, &length) == _http_download_status_succeeded);
        CHECK(data == payload && length == 8 && d.get_attempt_index() == i + 1);
    }
    CHECK(!failures && !downloads);
    CHECK(network_http_buffer_downloader_find_cache_entry(999) == -1);

    // A failed cache write cannot turn an already received playlist into a failure.
    d.m_cache_task_token = entries[127].memory_token;
    entries[127].state = Entry::_state_invalid;
    d.m_internal_status = Downloader::_internal_status_cache_submitting;
    CHECK(d.get_data(&data, &length) == _http_download_status_succeeded && data == payload && length == 8);
    CHECK(failures == 1 && !downloads);

    d.m_cache_task_token = entries[127].memory_token;
    d.m_internal_status = Downloader::_internal_status_cache_retrieving;
    CHECK(d.get_data(&data, &length) == _http_download_status_pending && !data);
    CHECK(d.m_internal_status == Downloader::_internal_status_download_started && failures == 2);
    // A cache hit whose read cannot start follows the regular miss path.
    d.m_internal_status = Downloader::_internal_status_none;
    CHECK(d.get_data(&data, &length) == _http_download_status_pending && !data);
    CHECK(failures == 3 && downloads == 1 && removed == 1);

    // Even a ready slot must not expose more bytes than were read.
    d.m_cache_task_token = entries[0].memory_token;
    d.m_internal_status = Downloader::_internal_status_cache_retrieving;
    d.m_download_buffer_count = 4;
    CHECK(d.get_data(&data, &length) == _http_download_status_pending && !data);
    CHECK(failures == 4 && d.m_internal_status == Downloader::_internal_status_download_started);
    return 0;
}
