// networkinglibxbox/network_http_buffer_downloader.obj: from the records 0x8f7e8 0x8fe00 0x93218 0x932e8 0x93358 0x933d8 0x93568 0x210cb8 0x3c3100 0x3c31d8 0x3c3578 0x3c3690 0x3c3738
// @flags /TP /O2 /Oc
#define NOD3D
#include <xtl.h>
#include "memory/static_arrays.h"
#include "math/random_math.h"
// @address 0x9f6b8 ?update@c_http_buffer_downloader@@QAAXXZ
// @address 0xa3170 ?get_data@c_http_buffer_downloader@@QAAJPAPBDPAJ@Z
// @address 0x3d9bc0 ?stop_cache_submit@c_http_buffer_downloader@@AAAXXZ
// @address 0x3d9bc0 ?stop_cache_retrieve@c_http_buffer_downloader@@AAAXXZ
#include "cseries/crt_xdk.h"
#include <ppcintrinsics.h>
#include "multithreading/synchronization.h"
#include "simulation/simulation.h"
#include "cache/security_functions.h"
#include "text/font_cache.h"
#include "networking/logic/storage/network_storage_manifest.h"
#include "networking/online/online_url.h"
#include "networking/session/network_session_parameters.h"
#include "networking/logic/storage/network_storage_cache_key_types.h"
#include "networking/logic/storage/network_storage_cache.h"
#include "networking/http_request_types.h"
#include "networking/logic/storage/network_http_buffer_downloader.h"
#include "networking/tools/network_blf.h"
#include "networking/logic/storage/network_http_request_hash.h"
#include "multithreading/synchronized_value.h"
#include "networking/tools/blf_authentication_types.h"

// @address 0x7d1930 g_network_storage_cache

// @address 0x90618 ?game_in_progress@@YA_NXZ

// @address 0x946a8 ?internal_critical_section_enter@@YAXJ@Z
// @address 0x947d0 ?internal_critical_section_leave@@YAXJ@Z

// @address 0x3c3e70 ?network_blf_buffer_reader_find_chunk@@YAPAXPBDKJFW4e_blf_file_authentication_type@@PAK@Z

#include "networking/logic/storage/network_http_request_queue.h"
#include "networking/online/online_service_record.h"
#include "cache/critical_sections_types.h"

#if !defined(_XBOX) || defined(__clang__)
extern "C" void __cdecl port_write_error(const char *text);

static void web_cache_failure(const c_url_string &url, const char *reason)
{
    // URLs may include player data. Only identify the kind of file in the log.
    const char *kind = strstr(url.get_string(), "/matchmaking_hopper_") ? "playlists" :
                       strstr(url.get_string(), "/network_configuration_") ? "network settings" : "online file";
    char line[160];
    csnzprintf(line, sizeof(line), "port: web cache: %s: %s\n", kind, reason);
    port_write_error(line);
}
#endif


// @address 0x41cc78 ??0c_network_http_request_description@@QAA@PBDW4e_http_request_type@@@Z
// @address 0x41cf98 ?cancel_request@c_network_http_request_queue@@QAAXJ@Z

static __forceinline long network_http_buffer_downloader_synchronized_get(c_synchronized_long *value)
{
    long result = value->value;
    __lwsync();
    return result;
}

static __forceinline float network_http_buffer_downloader_random_scale()
{
    random_seed_next(get_local_random_seed_address());
    unsigned short random = random_seed_high_half(get_local_random_seed_address());
    float result = (float)(double)(__int64)(unsigned int)random * 1.5259022e-05f + 1.0f;
    return result;
}

void c_http_buffer_downloader::update()
{
    if (m_url.m_url_string.m_string[0] != 0 && (game_in_progress() || m_internal_status != _internal_status_none))
    {
        long now = (long)GetTickCount();
        s_network_storage_cache_key key;
        online_url_make_cache_key(&m_url, &key);
        if (does_cache_entry_need_to_be_updated(&key))
            reset();
        if (m_internal_status == _internal_status_none)
        {
            bool cache_unavailable = false;
            bool have_hash = false;
            if (m_url.m_cachable_type != c_url_string::_cachable_type_no)
            {
                c_network_storage_manifest *manifest = (c_network_storage_manifest *)network_storage_manifest_get();
                long state = c_network_storage_manifest::_entry_state_no_manifest;
                if (manifest != 0)
                    state = manifest->get_entry_state(&key);
                if (state == c_network_storage_manifest::_entry_state_no_manifest)
                {
                    cache_unavailable = true;
                }
                else if (m_use_specified_hash != 0)
                {
                    have_hash = true;
                }
                else if (state == c_network_storage_manifest::_entry_state_tracked || state == c_network_storage_manifest::_entry_state_untracked_success)
                {
                    if (network_storage_manifest_get_hash((c_network_storage_manifest *)manifest, &key, &m_hash))
                        have_hash = true;
                }
                else if (state == c_network_storage_manifest::_entry_state_untracked_file_not_found)
                {
                    if (m_next_retry_milliseconds == -1 || now > m_next_retry_milliseconds)
                    {
                        m_internal_status = _internal_status_failed_file_not_found;
                        m_attempt_index = m_attempt_index + 1;
                    }
                    else
                    {
                        cache_unavailable = true;
                    }
                }
            }
            if (!cache_unavailable && m_internal_status == _internal_status_none)
            {
                if (have_hash && g_network_storage_cache.contains(&key, &m_hash))
                {
                    if (g_network_storage_cache.begin_get_buffer(&key, &m_hash, (char *)m_download_buffer, m_download_buffer_length, &m_download_buffer_count, &m_cache_task_token))
                        m_internal_status = _internal_status_cache_retrieving;
#if !defined(_XBOX) || defined(__clang__)
                    else
                        web_cache_failure(m_url, "could not start read, downloading again");
#endif
                }
#if !defined(_XBOX) || defined(__clang__)
                // A matching index entry can still be too large or fail to queue a read.
                if (m_internal_status == _internal_status_none)
#else
                else
#endif
                {
                    if (g_network_storage_cache.contains(&key, 0))
                        g_network_storage_cache.remove(&key);
                    if (m_next_retry_milliseconds == -1 || now > m_next_retry_milliseconds)
                        m_internal_status = _internal_status_download_started;
                }
            }
        }
        if (m_internal_status == _internal_status_cache_retrieving)
            update_cache_retrieve();
        else if (m_internal_status == _internal_status_cache_submitting)
            update_cache_submit();
        else if (m_internal_status == _internal_status_download_pending || m_internal_status == _internal_status_download_started)
            update_download();

        if (m_internal_status == _internal_status_succeeded || m_internal_status == _internal_status_cache_submitting)
        {
            m_next_retry_milliseconds = -1;
            m_next_retry_backoff_milliseconds = (int)(network_http_buffer_downloader_random_scale() * 2e+03f);
        }
        else if (m_automatic_retry_mode == _automatic_retry_mode_failed && m_internal_status == _internal_status_failed)
        {
            m_next_retry_milliseconds = (int)(network_http_buffer_downloader_random_scale() * (float)m_next_retry_backoff_milliseconds + (float)now);
            long next = m_next_retry_backoff_milliseconds * 2;
            m_next_retry_backoff_milliseconds = next > 300000 ? 300000 : next;
            m_internal_status = _internal_status_none;
            return;
        }
        else if (m_automatic_retry_mode == _automatic_retry_mode_failed_or_file_not_found && (m_internal_status == _internal_status_failed || m_internal_status == _internal_status_failed_file_not_found))
        {
            m_next_retry_milliseconds = (int)(network_http_buffer_downloader_random_scale() * (float)m_next_retry_backoff_milliseconds + (float)now);
            long next = m_next_retry_backoff_milliseconds * 2;
            m_next_retry_backoff_milliseconds = next > 300000 ? 300000 : next;
            m_internal_status = _internal_status_none;
            return;
        }
    }
}

long c_http_buffer_downloader::get_data(const char **out_data, long *out_data_length)
{
    update();
    if (out_data)
        *out_data = 0;
    if (m_internal_status == _internal_status_succeeded || m_internal_status == _internal_status_cache_submitting)
    {
        if (out_data)
            *out_data = m_download_buffer;
        if (out_data_length)
            *out_data_length = m_download_buffer_count;
    }
    return get_download_status_from_internal_status(m_internal_status);
}
// @address 0x2214f8 ?set_extra_headers@c_http_buffer_downloader@@QAAXPBD@Z
void c_http_buffer_downloader::set_extra_headers(const char *extra_headers)
{
    if (extra_headers != 0)
    {
        m_extra_headers.set(extra_headers);
    }
    else
    {
        m_extra_headers.clear();
    }
}

static __forceinline c_network_http_request_queue *network_http_request_queue_get(long queue_type)
{
    return &g_network_http_request_queues[queue_type];
}
__forceinline void c_http_buffer_downloader::stop_download()
{
    if (m_internal_status == _internal_status_download_pending)
    {
        network_http_request_queue_get(m_url.m_request_type)->cancel_request(m_request_cookie);
        m_internal_status = _internal_status_none;
    }
    else if (m_internal_status == _internal_status_download_started)
    {
        m_internal_status = _internal_status_none;
    }
}
// @address 0x3d9638 ?reset@c_http_buffer_downloader@@QAAXXZ
void c_http_buffer_downloader::reset()
{
    switch (m_internal_status)
    {
    case _internal_status_cache_retrieving:
        stop_cache_retrieve();
        break;
    case _internal_status_cache_submitting:
        stop_cache_submit();
        break;
    case _internal_status_download_started:
    case _internal_status_download_pending:
        stop_download();
        break;
    }
    m_internal_status = _internal_status_none;
    m_next_retry_backoff_milliseconds = 2000;
    m_next_retry_milliseconds = -1;
}
static __forceinline s_network_storage_cache_entry *network_http_buffer_downloader_cache_entries()
{
    return g_network_storage_cache.m_storage.entries;
}
static __forceinline long network_http_buffer_downloader_find_cache_entry(long request_cookie)
{
    s_network_storage_cache_entry *entries = network_http_buffer_downloader_cache_entries();
#if !defined(_XBOX) || defined(__clang__)
    // The Xbox byte limit only covers 120 of the 128 entries with 64-bit pointers.
    for (unsigned int index = 0; index < NUMBEROF(g_network_storage_cache.m_storage.entries); ++index)
        if (entries[index].memory_token == request_cookie)
            return index;
#else
    long index = 0;
    unsigned long offset = 0;
    do
    {
        if (entries[index].memory_token == request_cookie)
            return index;
        index++;
        offset += sizeof(s_network_storage_cache_entry);
    } while (offset < 0x5a00);
#endif
    return -1;
}
void c_http_buffer_downloader::stop_cache_retrieve()
{
    long request_cookie = m_cache_task_token;
    internal_critical_section_enter(k_crit_section_web_cache);
    if (g_network_storage_cache.m_initialized)
    {
        long index = network_http_buffer_downloader_find_cache_entry(request_cookie);
        if (index != -1)
            g_network_storage_cache.cancel_io_internal(index);
    }
    internal_critical_section_leave(k_crit_section_web_cache);
    m_cache_task_token = -1;
    m_internal_status = _internal_status_none;
}
void c_http_buffer_downloader::stop_cache_submit()
{
    long request_cookie = m_cache_task_token;
    internal_critical_section_enter(k_crit_section_web_cache);
    if (g_network_storage_cache.m_initialized)
    {
        long index = network_http_buffer_downloader_find_cache_entry(request_cookie);
        if (index != -1)
            g_network_storage_cache.cancel_io_internal(index);
    }
    internal_critical_section_leave(k_crit_section_web_cache);
    m_cache_task_token = -1;
    m_internal_status = _internal_status_none;
}
// @address 0x3d9ab0 ?update_cache_retrieve@c_http_buffer_downloader@@AAAXXZ
void c_http_buffer_downloader::update_cache_retrieve()
{
    bool data_ready = false;
    bool handled = false;
    long request_cookie = m_cache_task_token;
    internal_critical_section_enter(k_crit_section_web_cache);
    if (g_network_storage_cache.m_initialized)
    {
        long index = network_http_buffer_downloader_find_cache_entry(request_cookie);
        if (index != -1)
        {
            long state = network_http_buffer_downloader_cache_entries()[index].state;
            if (state != s_network_storage_cache_entry::_state_invalid)
            {
                if (state == s_network_storage_cache_entry::_state_ready || state == s_network_storage_cache_entry::_state_writing)
                    data_ready = network_http_buffer_downloader_synchronized_get(&network_http_buffer_downloader_cache_entries()[index].io_success) != 0;
                handled = true;
#if !defined(_XBOX) || defined(__clang__)
                if (data_ready)
                {
                    // Utility-drive files are padded to 4 KiB. Only expose the validated payload.
                    long size = network_http_buffer_downloader_cache_entries()[index].file_size;
                    if (size > m_download_buffer_count || size > m_download_buffer_length)
                        handled = false;
                    else
                        m_download_buffer_count = size;
                }
#endif
            }
        }
    }
    internal_critical_section_leave(k_crit_section_web_cache);
    if (handled)
    {
        if (!data_ready)
            return;
        long retry_count = m_attempt_index;
        m_cache_task_token = -1;
        m_internal_status = c_http_buffer_downloader::_internal_status_succeeded;
        m_attempt_index = retry_count + 1;
        return;
    }
    g_network_storage_cache.cancel_io_by_cookie(m_cache_task_token);
#if !defined(_XBOX) || defined(__clang__)
    web_cache_failure(m_url, "read or validation failed, downloading again");
#endif
    m_cache_task_token = -1;
    m_internal_status = c_http_buffer_downloader::_internal_status_download_started;
}
// @address 0x3d9c68 ?update_cache_submit@c_http_buffer_downloader@@AAAXXZ
void c_http_buffer_downloader::update_cache_submit()
{
    bool in_flight = false;
    bool handled = false;
    long request_cookie = m_cache_task_token;
    internal_critical_section_enter(k_crit_section_web_cache);
    if (g_network_storage_cache.m_initialized)
    {
        long index = network_http_buffer_downloader_find_cache_entry(request_cookie);
        if (index != -1)
        {
            long state = network_http_buffer_downloader_cache_entries()[index].state;
            if (state != s_network_storage_cache_entry::_state_invalid)
            {
                if (state == s_network_storage_cache_entry::_state_ready || state == s_network_storage_cache_entry::_state_reading)
                    in_flight = true;
                handled = true;
            }
        }
    }
    internal_critical_section_leave(k_crit_section_web_cache);
    if (handled)
    {
        if (in_flight)
        {
            m_internal_status = c_http_buffer_downloader::_internal_status_succeeded;
            m_cache_task_token = -1;
        }
    }
    else
    {
        stop_cache_submit();
#if !defined(_XBOX) || defined(__clang__)
        // The download succeeded before the optional write started. Keep its bytes
        // available to get_data() even if the cache couldn't save them.
        m_internal_status = _internal_status_succeeded;
        web_cache_failure(m_url, "write failed, using downloaded data");
#endif
    }
}
// @address 0xa31e0 ?get_download_status_from_internal_status@c_http_buffer_downloader@@SAJK@Z
long c_http_buffer_downloader::get_download_status_from_internal_status(unsigned long internal_status)
{
    long result = _http_download_status_none;
    switch (internal_status)
    {
    case _internal_status_none:
        result = _http_download_status_none;
        break;
    case _internal_status_cache_retrieving:
    case _internal_status_download_started:
    case _internal_status_download_pending:
        result = _http_download_status_pending;
        break;
    case _internal_status_cache_submitting:
    case _internal_status_succeeded:
        result = _http_download_status_succeeded;
        break;
    case _internal_status_failed:
        result = _http_download_status_failed;
        break;
    case _internal_status_failed_file_not_found:
        result = _http_download_status_failed_file_not_found;
        break;
    }
    return result;
}
// @address 0xa3260 ?set_url@c_http_buffer_downloader@@QAAXPBVc_url_string@@@Z
void c_http_buffer_downloader::set_url(const c_url_string *url)
{
    if (!url->is_equal(&m_url))
    {
        m_url.set(url);
        reset();
    }
}

static __forceinline bool network_http_buffer_downloader_hash_equal(const s_network_http_request_hash *a, const s_network_http_request_hash *b)
{
    return memcmp(a, b, sizeof(*a)) == 0;
}

// @address 0x9fcd0 ?does_cache_entry_need_to_be_updated@c_http_buffer_downloader@@AAA_NPBUs_network_storage_cache_key@@@Z
bool c_http_buffer_downloader::does_cache_entry_need_to_be_updated(const s_network_storage_cache_key *cache_key)
{
    c_network_storage_manifest *manifest = (c_network_storage_manifest *)network_storage_manifest_get();
    bool result = false;
    if (manifest != 0 && m_use_specified_hash == 0 && m_url.m_cachable_type != c_url_string::_cachable_type_no)
    {
        long state = manifest->get_entry_state(cache_key);
        if (state == c_network_storage_manifest::_entry_state_tracked)
        {
            if (m_internal_status == c_http_buffer_downloader::_internal_status_succeeded)
            {
                long now = (long)GetTickCount();
                long expiration_time = 0;
                if (manifest->m_manifest != 0)
                {
                    c_static_string<80> key_string(cache_key->value);
                    for (long entry_index = 0;
                        entry_index < network_blf_payload_long(manifest->m_manifest->entry_count);
                        entry_index++)
                    {
                        if (key_string.is_equal(manifest->m_manifest->entries[entry_index].cache_key.value))
                        {
                            expiration_time = manifest->m_manifest_entry_last_download_time[entry_index];
                            break;
                        }
                    }
                }
                if (now > expiration_time + 300000)
                {
                    s_network_http_request_hash hash;
                    result = !network_storage_manifest_get_hash(manifest, cache_key, &hash)
                        || !network_http_buffer_downloader_hash_equal(&hash, &m_hash);
                }
            }
        }
        else if (state == c_network_storage_manifest::_entry_state_none)
        {
            if (m_url.m_cachable_type == c_url_string::_cachable_type_on_success)
                result = m_internal_status == c_http_buffer_downloader::_internal_status_succeeded;
            else if (m_url.m_cachable_type == c_url_string::_cachable_type_on_success_and_failure)
                result = m_internal_status == c_http_buffer_downloader::_internal_status_succeeded
                    || m_internal_status == c_http_buffer_downloader::_internal_status_failed_file_not_found;
        }
    }
    return result;
}


static __forceinline void network_http_buffer_downloader_touch_manifest(c_network_storage_manifest *manifest, const s_network_storage_cache_key *key)
{
    if (manifest->m_manifest != 0)
    {
        c_static_string<80> key_string(key->value);
        for (long index = 0; index < network_blf_payload_long(manifest->m_manifest->entry_count); ++index)
        {
            if (key_string.is_equal(manifest->m_manifest->entries[index].cache_key.value))
            {
                manifest->m_manifest_entry_last_download_time[index] = GetTickCount();
                break;
            }
        }
    }
}

__forceinline void c_http_buffer_downloader::start_cache_submit(const s_network_storage_cache_key *cache_key, const s_network_http_request_hash *hash)
{
    m_hash = *hash;
    if (g_network_storage_cache.add_buffer(cache_key, m_download_buffer, m_download_buffer_count, &m_hash, &m_cache_task_token))
        m_internal_status = _internal_status_cache_submitting;
}

// @address 0x3d9710 ?update_download@c_http_buffer_downloader@@AAAXXZ
void c_http_buffer_downloader::update_download()
{
    c_network_http_request_queue *queue = network_http_request_queue_get(this->m_url.m_request_type);
    if (this->m_internal_status == c_http_buffer_downloader::_internal_status_download_started)
    {
        c_network_http_request_description description(
            this->m_url.m_url_string.m_string, this->m_http_post_source_set ? _http_request_type_post : _http_request_type_get);
        if (this->m_http_post_source_set)
            description.m_post_source = this->m_http_post_source;
        description.m_extra_headers.set(this->m_extra_headers.get_string());
        e_online_lsp_service_type service_type = (e_online_lsp_service_type)this->m_url.m_service_type;
        this->m_request_cookie = queue->start_request_into_buffer(service_type, &description, (char *)this->m_download_buffer, this->m_download_buffer_length);
        this->m_internal_status = this->m_request_cookie != 0 ? c_http_buffer_downloader::_internal_status_download_pending
                                                              : c_http_buffer_downloader::_internal_status_failed;
    }
    else if (this->m_internal_status == c_http_buffer_downloader::_internal_status_download_pending)
    {
        e_network_http_request_queue_failure_reason failure_reason;
        long result = ((long)(queue)
                ->is_fill_buffer_complete(this->m_request_cookie, (long *)(&this->m_download_buffer_count), 0,
                    &failure_reason));
        s_network_storage_cache_key key;
        online_url_make_cache_key(&m_url, &key);
        bool invalid_hash = false;
        if (result == _network_http_request_result_succeeded)
        {
            this->m_request_cookie = 0;
            this->m_internal_status = _internal_status_succeeded;
            ++this->m_attempt_index;
            if (this->m_url.m_cachable_type != c_url_string::_cachable_type_no)
            {
                s_network_http_request_hash hash;
                if (security_calculate_hash(this->m_download_buffer, this->m_download_buffer_count, true, &hash))
                {
                    if (this->m_use_specified_hash)
                    {
                        if (!network_http_buffer_downloader_hash_equal(&this->m_hash, &hash))
                            invalid_hash = true;
                        else if (g_network_storage_cache.add_buffer(&key, this->m_download_buffer, this->m_download_buffer_count, &this->m_hash, &this->m_cache_task_token))
                            this->m_internal_status = c_http_buffer_downloader::_internal_status_cache_submitting;
                    }
                    else
                    {
                        c_network_storage_manifest *manifest = (c_network_storage_manifest *)network_storage_manifest_get();
                        if (manifest != 0)
                        {
                            if (manifest->get_entry_state(&key) == c_network_storage_manifest::_entry_state_tracked)
                            {
                                s_network_http_request_hash expected_hash;
                                if (!network_storage_manifest_get_hash(manifest, &key, &expected_hash) ||
                                    !network_http_buffer_downloader_hash_equal(&hash, &expected_hash))
                                    invalid_hash = true;
                                else
                                    network_http_buffer_downloader_touch_manifest(manifest, &key);
                            }
                            else
                                manifest->add_untracked_entry(&key, &hash, this->m_url.m_untracked_cache_lifetime_seconds);
                        }
                        if (!invalid_hash)
                        {
                            this->start_cache_submit(&key, &hash);
                        }
                    }
                }
                else
                    invalid_hash = true;
            }
        }
        if (invalid_hash || result == _network_http_request_result_failed)
        {
            this->m_request_cookie = 0;
            this->m_internal_status = !invalid_hash && failure_reason == _network_http_request_queue_failure_reason_file_not_found ? _internal_status_failed_file_not_found : _internal_status_failed;
            ++this->m_attempt_index;
            if (failure_reason == _network_http_request_queue_failure_reason_file_not_found && this->m_url.m_cachable_type == c_url_string::_cachable_type_on_success_and_failure)
            {
                c_network_storage_manifest *manifest = (c_network_storage_manifest *)network_storage_manifest_get();
                if (manifest != 0)
                    manifest->add_untracked_entry(&key, 0, this->m_url.m_untracked_cache_lifetime_seconds);
            }
        }
    }
}
