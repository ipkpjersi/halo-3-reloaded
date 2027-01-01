// networkinglibxbox/network_storage_cache.obj: from the records 0x404620 0x404800 0x404948 0x404c08 0x404eb0 0x404f18 0x405030 0x4050b8 0x405210 0x4052c0 0x405358 0x4054e8 0x4057c8 0x4059c8 0x405a18 0x492960 0x492ba8 0x4a64e8
#include "interface/gui_custom_bitmap_storage.h"
#include "shell/utility_drive.h"
#include "multithreading/synchronization_types.h"
#include <stdarg.h>
#include "multithreading/synchronization.h"
#include "cache/security_functions.h"
#include "tag_files/files.h"
#include "tag_files/files_windows.h"
#include "text/font_cache.h"
#include "saved_games/content_catalogue.h"
#include "networking/logic/storage/network_storage_cache.h"
#include "cseries/async.h"
#include "networking/logic/storage/network_http_buffer_downloader.h"
#include "multithreading/synchronized_value.h"
#include "cseries/async_helpers.h"
#include "networking/logic/storage/network_storage_cache_key_types.h"
#include "networking/logic/storage/network_storage_bitmap_load_task_types.h"
#include "networking/tools/network_blf.h"
#include "tag_files/files_windows_types.h"
#include "networking/logic/storage/network_storage_manifest_internals.h"
#include "networking/logic/storage/network_storage_cache_types.h"
#include "memory/data_types.h"
#include "networking/tools/blf_authentication_types.h"
#include <string.h>
#include "networking/logic/storage/network_http_request_hash.h"
#include "cseries/async_file_write.h"
#include "text/text_group.h"
#include <ppcintrinsics.h>
#include "tag_files/file_reference.h"
#include "cseries/async_completion.h"
#include "networking/online/online_url.h"
#include "networking/logic/network_storage_cache_services.h"
#include "cseries/byte_swapping.h"
#include "cache/critical_sections_types.h"
#if !defined(_XBOX) || defined(__clang__)
#include <stdlib.h>
#include "interface/custom_map_image_port.h"
extern "C" void __cdecl port_write_error(const char *text);
#endif

// @flags /TP /O2 /Oc
// @address 0x41c4a8 ??$sprintf_s@$0BAE@@@YAHAAY0BAE@DPBDZZ

c_network_storage_cache g_network_storage_cache = { false, 1, 0 };

// @address 0x5a8188 vsprintf_s
struct s_file_reference;

struct c_static_string41 {
  char s[41];
  inline long length() const {
    const char *p = s;
    unsigned long length = 0;
    do {
      char c = *p++;
      if (c == 0)
        break;
      length++;
    } while (length < 41);
    return length;
  }
  const char *append_print(const char *format, ...);
};

// 0x4a64e8: bitmap storage slot lookup + load

// 0x492960: cache load operation state machine

struct s_cache_load_operation {
    long state;
    s_file_reference *file;
    unsigned long file_size;
    char *buffer;
    unsigned long capacity;
    long destination;
    long context;
    long *cancelled;
    long *completed;
    unsigned char mounted;
};
struct s_cache_load_chunk {
    long version;
    long size;
    char data[1];
};

namespace {
static __forceinline void network_storage_cache_leave_add_buffer_lock(long index);
class c_network_storage_cache_add_buffer_scope_lock {
public:
 __forceinline c_network_storage_cache_add_buffer_scope_lock() { internal_critical_section_enter(k_crit_section_web_cache); }
 __forceinline ~c_network_storage_cache_add_buffer_scope_lock() { network_storage_cache_leave_add_buffer_lock(50); }
};
struct s_network_storage_cache_scope_lock {
 __forceinline s_network_storage_cache_scope_lock() { internal_critical_section_enter(k_crit_section_web_cache); }
 __forceinline ~s_network_storage_cache_scope_lock() { internal_critical_section_leave(k_crit_section_web_cache); }
};
static __forceinline void network_storage_cache_leave_add_buffer_lock(long index)
{
 s_synchronization_globals *globals = &g_synch_globals;
 _InterlockedDecrement(&globals->critical_section[index].lock_count.value);
 RtlLeaveCriticalSection(&globals->critical_section[index].critical_section);
}

// @address 0x1aefc8 ?security_calculate_hash@@YA_NPBDK_NPAUs_network_http_request_hash@@@Z
// @address 0x946a8 ?internal_critical_section_enter@@YAXJ@Z
// @address 0x947d0 ?internal_critical_section_leave@@YAXJ@Z

}

template<unsigned int buffer_size>
int sprintf_s(char (&buffer)[buffer_size], const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    int result = vsprintf_s(buffer, buffer_size, format, arguments);
    return result;
}

template int sprintf_s<260>(char (&buffer)[260], const char *format, ...);

extern "C" {
// @address 0x92370 _vsnprintf

}

static __forceinline bool network_storage_cache_generate_file_name(char *file_name,const s_network_storage_cache_key *key)
{
 s_network_http_request_hash hash;
 bool result=security_calculate_hash(key->value,strlen(key->value),true,&hash);
 if(result) {
  c_static_string41 name;
  name.s[0]=0;
  for(unsigned int i=0;i<20;i++) name.append_print("%02x",hash.hash[i]);
  strncpy(file_name,name.s,41);
  file_name[40]=0;
 }
 return result;
}

static __forceinline long network_storage_cache_synchronized_get(c_synchronized_long *value)
{
 long result=value->value;
 __lwsync();
 return result;
}
// @address 0x41b4b0 network_storage_cache_update
extern "C" void network_storage_cache_update(c_network_storage_cache *cache)
{
 c_network_storage_cache_add_buffer_scope_lock lock;
 if(cache->m_storage.m_write_handle!=-1) {
  if(network_storage_cache_synchronized_get(&cache->m_storage.m_write_ready)) cache->m_storage.m_write_handle=-1;
 } else if(cache->m_storage.m_dirty) {
  s_network_storage_cache_index *index=(s_network_storage_cache_index *)cache->m_storage.m_write_buffer;
  long *count=&index->entry_count;
  char *out=index->entries;
  *count=0;
  for(unsigned int i=0;i<128;i++) {
   if(cache->m_storage.entries[i].state==s_network_storage_cache_entry::_state_ready || cache->m_storage.entries[i].state==s_network_storage_cache_entry::_state_writing) {
    (*count)++;
    memcpy(out,&cache->m_storage.entries[i].cache_key,
        sizeof(cache->m_storage.entries[i].cache_key) + sizeof(cache->m_storage.entries[i].hash)
            + sizeof(cache->m_storage.entries[i].file_size) + sizeof(cache->m_storage.entries[i].filename));
    out+=148;
   }
  }
  cache->m_storage.m_write_size=out-cache->m_storage.m_write_buffer;
  cache->m_storage.m_write_handle = async_write_buffer_to_file("cache1:\\webcache\\dir_001", cache->m_storage.m_write_buffer,
        cache->m_storage.m_write_size, _async_category_background_copy, _async_priority_blocking_generic,
      (void *)5, &cache->m_storage.m_write_overlapped, &cache->m_storage.m_write_ready);
  cache->m_storage.m_dirty=false;
 }
 for(unsigned int i=0;i<128;i++) {
  s_network_storage_cache_entry *entry=&cache->m_storage.entries[i];
  if(entry->state==s_network_storage_cache_entry::_state_reading && network_storage_cache_synchronized_get(&entry->io_done)) {
   if(network_storage_cache_synchronized_get(&entry->io_success)) {
    bool ok=security_validate_hash(entry->read_buffer,entry->file_size,true,&entry->hash,0);
    entry->read_buffer=0;
    entry->state=ok!=0;
   } else {
    entry->state=s_network_storage_cache_entry::_state_invalid;
    entry->read_buffer=0;
   }
   entry->task_id=-1;
#if !defined(_XBOX) || defined(__clang__)
   // Forget failed reads on disk even if the replacement download also fails.
   if(entry->state==s_network_storage_cache_entry::_state_invalid)
    cache->m_storage.m_dirty=true;
#endif
  } else if(entry->state==s_network_storage_cache_entry::_state_writing && network_storage_cache_synchronized_get(&entry->io_done)) {
   entry->task_id=-1;
   entry->state=network_storage_cache_synchronized_get(&entry->io_success)!=0;
#if !defined(_XBOX) || defined(__clang__)
   if(entry->state==s_network_storage_cache_entry::_state_invalid)
    cache->m_storage.m_dirty=true;
#endif
  } else if(entry->state==s_network_storage_cache_entry::_state_deleting && network_storage_cache_synchronized_get(&entry->io_done)) {
   entry->state=s_network_storage_cache_entry::_state_invalid;
   entry->task_id=-1;
  }
 }
}
// @address 0x41b770 ?add_buffer@c_network_storage_cache@@QAA_NPBUs_network_storage_cache_key@@PBDJPBUs_network_http_request_hash@@PAJ@Z
bool c_network_storage_cache::add_buffer(
    const s_network_storage_cache_key *cache_key, const char *buffer, long buffer_size, const s_network_http_request_hash *hash, long *task_token)
{
 c_network_storage_cache_add_buffer_scope_lock lock;
 bool result=false;
 if(m_initialized && strlen(cache_key->value)<80 && resize_cache(buffer_size)) {
  long index=contains_internal(cache_key,hash);
  if(index!=-1) {
   cancel_io_internal(index);
   result=true;
  } else {
   for(unsigned int i=0;i<128;i++) {
    if(m_storage.entries[i].state==s_network_storage_cache_entry::_state_invalid) {
     index=i;
     break;
    }
   }
   if(index!=-1) {
    strcpy_s(m_storage.entries[index].cache_key.value,80,cache_key->value);
    result=network_storage_cache_generate_file_name(m_storage.entries[index].filename,cache_key);
   }
  }
  if(result) {
   char path[260];
   sprintf_s(path,"%s\\%s","cache1:\\webcache",m_storage.entries[index].filename);
   m_storage.entries[index].hash=*hash;
   result=false;
   m_storage.entries[index].file_size=buffer_size;
   GetSystemTimeAsFileTime(&m_storage.entries[index].file_time);
   m_storage.entries[index].memory_token=m_next_token;
   m_next_token++;
   m_storage.entries[index].task_id=async_write_buffer_to_file(path, buffer, buffer_size, _async_category_background_copy, _async_priority_blocking_generic,
       (void *)5, &m_storage.entries[index].io_success, &m_storage.entries[index].io_done);
   m_storage.entries[index].state=s_network_storage_cache_entry::_state_writing;
   if(m_storage.entries[index].task_id!=-1) {
    if(task_token) *task_token=m_storage.entries[index].memory_token;
    result=true;
    m_storage.m_dirty=true;
   }
#if !defined(_XBOX) || defined(__clang__)
   else {
    // No task will complete this slot. remove() only finds ready entries.
    m_storage.entries[index].state=s_network_storage_cache_entry::_state_invalid;
    m_storage.m_dirty=true;
    port_write_error("port: web cache: could not queue write, using downloaded data\n");
   }
#endif
  }
  if(!result && index!=-1) remove(&m_storage.entries[index].cache_key);
 }
 return result;
}

// @address 0x41ba18 ?contains@c_network_storage_cache@@QAA_NPBUs_network_storage_cache_key@@PBUs_network_http_request_hash@@@Z
bool c_network_storage_cache::contains(const s_network_storage_cache_key *cache_key,const s_network_http_request_hash *hash) {
 bool result=false;
 s_network_storage_cache_scope_lock lock;
 if(m_initialized) result=contains_internal(cache_key,hash)!=-1;
 return result;
}
// @address 0x41ba80 ?begin_get_buffer@c_network_storage_cache@@QAA_NPBUs_network_storage_cache_key@@PBUs_network_http_request_hash@@PADJPAJ3@Z
bool c_network_storage_cache::begin_get_buffer(const s_network_storage_cache_key *cache_key, const s_network_http_request_hash *hash,
    char *buffer, long buffer_length, long *buffer_count, long *task_token)
{
    s_network_storage_cache_scope_lock lock;
    bool result = false;
    if (m_initialized)
    {
        long index = contains_internal(cache_key, hash);
        if (index != -1 && buffer_length >= m_storage.entries[index].file_size)
        {
            char path[260];
            sprintf_s(path, "%s\\%s", "cache1:\\webcache", m_storage.entries[index].filename);
            cancel_io_internal(index);
            m_storage.entries[index].memory_token = m_next_token;
            m_next_token++;
            if (task_token)
                *task_token = m_storage.entries[index].memory_token;
            m_storage.entries[index].task_id = async_read_entire_file(path, buffer, buffer_length, (unsigned long *)buffer_count,
                _async_category_online_files, _async_priority_important_non_blocking, &m_storage.entries[index].io_success, &m_storage.entries[index].io_done);
            if (m_storage.entries[index].task_id != -1)
            {
                m_storage.entries[index].read_buffer = buffer;
                result = true;
                m_storage.entries[index].state = s_network_storage_cache_entry::_state_reading;
                GetSystemTimeAsFileTime(&m_storage.entries[index].file_time);
            }
        }
    }
    return result;
}
// @address 0x1bec20 ?file_reference_create_from_path@@YAPAUs_file_reference@@PAU1@PBD_N@Z
// @address 0x1bd910 ?file_exists@@YA_NPBUs_file_reference@@@Z
// @address 0x8c3f05 g_utility_drive_mounted
// @address 0x1bdbd8 ?file_open@@YA_NPAUs_file_reference@@KPAK@Z
// @address 0x1bdfe8 ?file_close@@YA_NPAUs_file_reference@@@Z
// @address 0x1be200 ?file_read@@YA_NPAUs_file_reference@@K_NPAX@Z
// @address 0x1be360 ?file_get_size@@YA_NPBUs_file_reference@@PAK@Z

// @address 0x94f90 ?simple_yield_function@@YA_NPAVc_synchronized_long@@@Z
// @address 0x1ffc58 ?delete_file_callback@@YA?AW4e_async_completion@@PAUs_async_task@@@Z
static __forceinline void network_storage_cache_synchronized_set(c_synchronized_long *value, long new_value)
{
    __lwsync();
    _InterlockedExchange(&value->value, new_value);
}
static __forceinline long network_storage_cache_async_delete_file(
    const char *file_path, bool is_directory, long priority, c_synchronized_long *success, c_synchronized_long *done)
{
    if (success)
        network_storage_cache_synchronized_set(success, 0);
    s_async_task task;
    memset(&task, 0, sizeof(task));
    strncpy(task.delete_file.file_name, file_path, sizeof(task.delete_file.file_name));
    task.delete_file.file_name[sizeof(task.delete_file.file_name) - 1] = 0;
    task.delete_file.is_directory = is_directory;
    task.delete_file.success = success;
    return ::async_task_add_ex(static_cast<e_async_priority>(priority), &task, _async_category_online_files,
        delete_file_callback, done, true);
}

// @tu0-address 0x405030 ?cancel_io_by_cookie@c_network_storage_cache@@QAAXJ@Z
void c_network_storage_cache::cancel_io_by_cookie(long request_cookie)
{
    s_network_storage_cache_scope_lock lock;
    if (m_initialized)
    {
        long index = -1;
        for (unsigned int i = 0; i < 128; i++)
        {
            if (m_storage.entries[i].memory_token == request_cookie)
            {
                index = i;
                break;
            }
        }
        if (index != -1)
            cancel_io_internal(index);
    }
}

// @address 0x41bb98 ?remove@c_network_storage_cache@@QAA_NPBUs_network_storage_cache_key@@@Z
bool c_network_storage_cache::remove(const s_network_storage_cache_key *cache_key)
{
    s_network_storage_cache_scope_lock lock;
    bool result = false;
    if (m_initialized)
    {
        long index = contains_internal(cache_key, 0);
        result = index != -1;
        if (result)
        {
            cancel_io_internal(index);
            char path[260];
            sprintf_s(path, "%s\\%s", "cache1:\\webcache", m_storage.entries[index].filename);
            s_file_reference file;
            // match: 0x41bb98: first-byte stb + 271B memset; one memset emits a 272B call
            *(char *)&file = 0;
            memset((char *)&file + 1, 0, sizeof(file) - 1);
            file_reference_create_from_path(&file, path, false);
            m_storage.entries[index].task_id = network_storage_cache_async_delete_file(path, false, _async_priority_important_non_blocking,
        &m_storage.entries[index].io_success, &m_storage.entries[index].io_done);
            if (m_storage.entries[index].task_id != -1)
                m_storage.entries[index].state = s_network_storage_cache_entry::_state_deleting;
            result = true;
            m_storage.m_dirty = result;
        }
    }
    return result;
}
// @address 0x41bcf0 ?contains_internal@c_network_storage_cache@@AAAJPBUs_network_storage_cache_key@@PBUs_network_http_request_hash@@@Z
long c_network_storage_cache::contains_internal(const s_network_storage_cache_key *cache_key,const s_network_http_request_hash *hash) {
 long result=-1;
 c_static_string<80> key_string(cache_key->value);
 for(unsigned int i=0;i<128;i++) {
  if(m_storage.entries[i].state==s_network_storage_cache_entry::_state_ready && key_string.is_equal(m_storage.entries[i].cache_key.value)) {
   if(!hash || memcmp(&m_storage.entries[i].hash,hash,sizeof(*hash))==0) result=i;
  }
 }
 return result;
}
// @address 0x41bda0 ?cancel_io_internal@c_network_storage_cache@@AAAXJ@Z
void c_network_storage_cache::cancel_io_internal(long task_index)
{
    if (m_storage.entries[task_index].task_id != -1)
    {
        internal_async_yield_until_done(&m_storage.entries[task_index].io_done, simple_yield_function, true, false, 0, 0);
        m_storage.entries[task_index].task_id = -1;
        if (m_storage.entries[task_index].state == s_network_storage_cache_entry::_state_reading)
        {
            m_storage.entries[task_index].read_buffer = NULL;
        }
    }
    m_storage.entries[task_index].state = s_network_storage_cache_entry::_state_invalid;
}

// @address 0x41c4f8 ?append_print@c_static_string41@@QAAPBDPBDZZ
inline const char *c_static_string41::append_print(const char *format, ...)
{
  long current_length = this->length();
  long remaining = 41 - current_length;
  char *end = this->s + current_length;
  va_list args;
  va_start(args, format);
  _vsnprintf(end, remaining - 1, format, args);
  end[remaining - 1] = 0;
  return this->s;
}


// @address 0x41be38 ?resize_cache@c_network_storage_cache@@AAA_NJ@Z
bool c_network_storage_cache::resize_cache(long new_file_size)
{
    bool result = true;
    long total_size;
    unsigned __int64 oldest_time;
    do {
        total_size = new_file_size;
        long i = 0;
        do {
            if (m_storage.entries[i].state)
                total_size += m_storage.entries[i].file_size;
        } while ((unsigned long)++i < 128);
        if (total_size > m_max_cache_size) {
            long oldest_index = -1;
            long i = 0;
            do {
                if (m_storage.entries[i].state) {
                    unsigned __int64 entry_time = ((unsigned __int64)m_storage.entries[i].file_time.dwHighDateTime << 32)
                        | m_storage.entries[i].file_time.dwLowDateTime;
                    if (i == 0 || entry_time < oldest_time) {
                        oldest_time = entry_time;
                        oldest_index = i;
                    }
                }
            } while (128 > (unsigned long)++i);
            if (oldest_index == -1)
                return true;
            char path[260];
            sprintf_s(path, "%s\\%s", "cache1:\\webcache", m_storage.entries[oldest_index].filename);
            s_file_reference file;
            // match: 0x41be38: first-byte stb + 271B memset; one memset emits a 272B call
            *(char *)&file = 0;
            memset((char *)&file + 1, 0, sizeof(file) - 1);
            memset(&file, 0, sizeof(file));
            file.signature = 0x66696c6f;
            file.location = -1;
            file.handle = (void *)-1;
            if (file.flags & FLAG(_has_filename_bit))
                ::file_path_remove_name((char *)(file.path));
            file_path_add_name(file.path, 256, path);
            file.flags |= FLAG(_has_filename_bit);
            result = ::file_delete(&file);
            if (!result)
                break;
            m_storage.entries[oldest_index].state = s_network_storage_cache_entry::_state_invalid;
        }
    } while (total_size > m_max_cache_size);
    return result;
}

static __forceinline bool network_storage_cache_valid_hex_filename_string(const char *filename,long filename_buffer_length) {
 bool result=true;
 long i=0; if(filename_buffer_length>1) do { result &= (filename[i]>='0' && filename[i]<='9') || (filename[i]>='a' && filename[i]<='f'); } while(++i<filename_buffer_length-1);
 result &= filename[filename_buffer_length-1]==0;
 return result;
}
static __forceinline long network_storage_cache_name_length(const char *text) {
 const char *s=text; unsigned long length=0; while(length<41 && *s++) ++length; return length;
}
struct s_find_file_data;
struct s_file_last_modification_date;
static __forceinline bool network_storage_cache_cache_entries_filename_valid(const char *filename) {
 bool result=true;
 const char *p=filename+1;
 for(long i=0;i<8;i++) {
  for(long j=-1;j<4;j++)
   result &= (p[j]>='0' && p[j]<='9') || (p[j]>='a' && p[j]<='f');
  p+=5;
 }
 result &= filename[40]==0;
 return result;
}
// @address 0x41bfc8 ?read_cache_entries@c_network_storage_cache@@AAA_NXZ
bool c_network_storage_cache::read_cache_entries()
{
    bool result = false;
    long count;
    for (long i = 0; i < 128; i++)
        clear_entry(i);

    s_file_reference file;
    // match: 0x41bfc8: first-byte stb + 271B memset; one memset emits a 272B call
    *(char *)&file = 0;
    memset((char *)&file + 1, 0, sizeof(file) - 1);
    file_reference_create_from_path(&file, "cache1:\\webcache\\dir_001", false);
    if (file_exists(&file))
    {
        if (file_open(&file, FLAG(_permission_read_bit), (unsigned long *)&count))
        {
            if (file_get_size(&file, (unsigned long *)&count) && (unsigned long)count >= 4)
            {
                unsigned long file_size = count;
                count = 0;
                if (file_read(&file, 4, true, &count)
#if !defined(_XBOX) || defined(__clang__)
                    && count >= 0
#endif
                    && count <= 128 && (unsigned long)(count * 148 + 4) <= file_size)
                {
                    result = true;
                    for (long i = 0; i < count; i++)
                    {
                        m_storage.entries[i].state = s_network_storage_cache_entry::_state_invalid;
                        if (!file_read(&file, 148, true, &m_storage.entries[i].cache_key))
                        {
                            result = false;
                            break;
                        }
                        m_storage.entries[i].cache_key.value[79] = 0;
                        m_storage.entries[i].filename[40] = 0;
                        if (!network_storage_cache_cache_entries_filename_valid(m_storage.entries[i].filename))
                        {
                            result = false;
                            break;
                        }
#if !defined(_XBOX) || defined(__clang__)
                        // The indexed length is also the size used to validate the read buffer.
                        if (m_storage.entries[i].file_size < 0 || m_storage.entries[i].file_size > m_max_cache_size)
                        {
                            port_write_error("port: web cache: ignoring entry with invalid size\n");
                            m_storage.m_dirty = true;
                            continue;
                        }
#endif
                        m_storage.entries[i].state = s_network_storage_cache_entry::_state_ready;
                    }
                }
            }
            file_close(&file);
        }
#if !defined(_XBOX) || defined(__clang__)
        if (!result)
            port_write_error("port: web cache: cannot read index, rebuilding cache\n");
#endif
    }
    return result;
}
// @address 0x41c2a8 ?clean_cache_directory@c_network_storage_cache@@AAAXXZ
void c_network_storage_cache::clean_cache_directory()
{
    s_file_reference directory;
    file_reference_create_from_path(&directory, "cache1:\\webcache", true);
    s_find_file_data find;
    find_files_start(&find, 0, &directory, "*.*");
    s_file_reference file;
    while (find_files_next(&find, &file, 0)) {
        bool keep = true;
        c_static_string<41> name;
        char filename[256];
        file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), filename, 256);
        name.set(filename);
        if (name.is_equal("dir_001")) keep = true;
        else {
            keep &= strlen(filename) == network_storage_cache_name_length(name.get_string());
            keep &= network_storage_cache_valid_hex_filename_string(name.get_string(), 41);
            if (keep) {
                keep = false;
                for (unsigned long i = 0; i < 128; i++) {
                    if (m_storage.entries[i].state && name.is_equal(m_storage.entries[i].filename)) { keep = true; break; }
                }
            }
        }
        if (!keep) file_delete(&file);
    }
    find_files_end(&find);
}


// @address 0x3ea9f8 network_storage_manifest_reset
extern "C" void network_storage_manifest_reset(c_network_storage_manifest *manifest_state)
{
    c_network_storage_manifest *manifest = manifest_state;
    c_url_string url;
    online_url_make_network_manifest(&url);
    manifest->m_next_refresh_time_milliseconds = 0;
    manifest->m_downloader.set_url(&url);
    manifest->m_downloader.reset();
    manifest->m_manifest = 0;
    manifest->m_manifest_download_error = false;
}
// @address 0x41b368 ?initialize@c_network_storage_cache@@QAA_NJ@Z
bool c_network_storage_cache::initialize(long max_cache_size)
{
    c_network_storage_cache_add_buffer_scope_lock lock;
    for (long i = 0; i < 128; i++) {
        m_storage.entries[i].task_id = -1;
        m_storage.entries[i].state = s_network_storage_cache_entry::_state_invalid;
    }
    bool result = g_utility_drive_mounted;
    m_max_cache_size = 0x3200000;
    if (result) {
        s_file_reference file;
        // match: 0x41b368: first-byte stb + 271B memset; one memset emits a 272B call
        *(char *)&file = 0;
        memset((char *)&file + 1, 0, sizeof(file) - 1);
        file_reference_create_from_path(&file, "cache1:\\webcache", true);
        if (!file_exists(&file))
            result = file_create_parent_directories_if_not_present(&file);
        if (result) {
            result = read_cache_entries();
            if (result)
                clean_cache_directory();
            else if (file_delete_recursive(&file))
                result = file_create(&file);
            m_initialized = result;
        }
    }
    return result;
}


// @address 0x4bddc8 ?load_bitmap_from_buffer@c_gui_custom_bitmap_storage_manager@@QAA_NJPBXKJ@Z
bool c_gui_custom_bitmap_storage_manager::load_bitmap_from_buffer(
    long bitmap_storage_index, const void *buffer, unsigned long buffer_length, long aspect_ratio)
{
    bool result = false;
    internal_critical_section_enter(k_crit_section_ui_custom_bitmaps_lock);
    s_data_array *array = m_bitmap_storage_items;
    s_bitmap_storage_handle_datum *slot = 0;
    if (bitmap_storage_index != -1 && (bitmap_storage_index & 0xffff) < array->count)
    {
        s_bitmap_storage_handle_datum *candidate = (s_bitmap_storage_handle_datum *)(array->data + array->size * (bitmap_storage_index & 0xffff));
        if (candidate->identifier != 0 && candidate->identifier == (int)bitmap_storage_index >> 16)
        {
            slot = candidate;
            slot->state = _bitmap_storage_state_loading;
        }
    }
    internal_critical_section_leave(k_crit_section_ui_custom_bitmaps_lock);
    if (slot != 0)
    {
        long limit = m_d3dx_scratch_buffer_length;
        void *base = m_d3dx_scratch_buffer;
        result = slot->storage_item.load_from_file_or_buffer(0, buffer, buffer_length, base, limit, aspect_ratio);
        internal_critical_section_enter(k_crit_section_ui_custom_bitmaps_lock);
        slot->state = result ? _bitmap_storage_state_ready : _bitmap_storage_state_none;
        internal_critical_section_leave(k_crit_section_ui_custom_bitmaps_lock);
    }
    return result;
}

struct s_data_array;

// @address 0x4a9e88 load_image_from_buffer_callback
extern "C" int load_image_from_buffer_callback(s_load_image_from_buffer_task *task)
{
    if (g_gui_custom_bitmap_storage_manager.load_bitmap_from_buffer(task->storage_item_index, task->buffer, task->buffer_length,
        task->desired_aspect_ratio))
        network_storage_cache_synchronized_set(task->success, 1);
    return _async_completion_done;
}

// @address 0x3c3e70 ?network_blf_buffer_reader_find_chunk@@YAPAXPBDKJFW4e_blf_file_authentication_type@@PAK@Z

#if !defined(_XBOX) || defined(__clang__)
static const unsigned long k_custom_bitmap_max_file_size = 16u * 1024u * 1024u;
static const unsigned long k_custom_bitmap_heap_capacity = 0xffffffffu;

static bool network_storage_cache_open_map_image_file(s_file_reference *file, bool *out_is_raw)
{
    char candidate[sizeof(file->path)];
    int suppress_errors = 0;
    int is_raw = 0;
    *out_is_raw = false;
    for (int attempt = 0;
         port_custom_map_image_candidate_path(
             file->path, attempt, candidate, sizeof(candidate), &suppress_errors, &is_raw);
         attempt++) {
        s_file_reference trial;
        file_reference_create_from_path(&trial, candidate, false);
        trial.location = file->location;
        unsigned long error = 0;
        if (file_open(&trial, suppress_errors ? FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit) : FLAG(_permission_read_bit), &error)) {
            *file = trial;
            *out_is_raw = is_raw != 0;
            return true;
        }
    }
    return false;
}
#endif

// @address 0x4a9c40 load_image_from_blf_file_callback
extern "C" e_async_completion load_image_from_blf_file_callback(s_cache_load_operation *operation)
{
    bool progress = false;
    bool complete = false;
    long cancelled = *operation->cancelled;
    __lwsync();
    bool abort = cancelled != 0;
    if (operation->state == 0) {
        if (!abort) {
            char path[256];
            operation->mounted = content_catalogue_open_dlc(file_reference_get_name(operation->file, _name_full_mask, path, 256), true);
#if !defined(_XBOX) || defined(__clang__)
            if (port_config_modded_maps()) {
                bool is_raw_file = false;
                if (network_storage_cache_open_map_image_file(operation->file, &is_raw_file)) {
                    if (file_get_size(operation->file, &operation->file_size)) {
                        if (!is_raw_file) {
                            // Keep original retail size rules for .blf files (e.g. 48 KB buffer limit).
                            if (operation->file_size < operation->capacity) {
                                progress = true;
                                operation->state = 1;
                            }
                        } else if (operation->file_size == 0 || operation->file_size > k_custom_bitmap_max_file_size) {
                            port_custom_map_image_log_failure(
                                operation->file->path,
                                operation->file_size == 0 ? "is empty" : "exceeds 16 MiB file size limit",
                                operation->file_size, 0);
                        } else if (operation->file_size < operation->capacity) {
                            progress = true;
                            operation->state = 1;
                        } else {
                            char *heap_buffer = static_cast<char *>(malloc(operation->file_size));
                            if (heap_buffer != 0) {
                                operation->buffer = heap_buffer;
                                operation->capacity = k_custom_bitmap_heap_capacity;
                                progress = true;
                                operation->state = 1;
                            } else {
                                port_custom_map_image_log_failure(
                                    operation->file->path, "failed to allocate read buffer", operation->file_size, 0);
                            }
                        }
                    }
                    if (!progress)
                        file_close(operation->file);
                }
            } else {
                unsigned long error;
                if (file_open(operation->file, FLAG(_permission_read_bit), &error)) {
                    if (file_get_size(operation->file, &operation->file_size) && operation->file_size < operation->capacity) {
                        progress = true;
                        operation->state = 1;
                    }
                    if (!progress)
                        file_close(operation->file);
                }
            }
#else
            unsigned long error;
            if (file_open(operation->file, 1, &error)) {
                if (file_get_size(operation->file, &operation->file_size) && operation->file_size < operation->capacity) {
                    progress = true;
                    operation->state = 1;
                }
                if (!progress)
                    file_close(operation->file);
            }
#endif
        }
    } else if (operation->state == 1) {
        if (!abort && file_read(operation->file, operation->file_size, true, operation->buffer)) {
            file_close(operation->file);
            progress = true;
            operation->state = 2;
        }
        if (!progress)
            file_close(operation->file);
    } else if (operation->state == 2) {
        if (!abort) {
#if !defined(_XBOX) || defined(__clang__)
            bool decoded = false;
            if (port_config_modded_maps() && port_custom_map_image_has_raw_extension(operation->file->path)) {
                unsigned int width = 0, height = 0;
                int check = port_custom_map_image_check_raw_image(
                    operation->buffer, operation->file_size, &width, &height);
                if (check > 0) {
                    decoded = g_gui_custom_bitmap_storage_manager.load_bitmap_from_buffer(operation->destination,
                        operation->buffer, operation->file_size, operation->context);
                    if (!decoded) {
                        port_custom_map_image_log_failure(
                            operation->file->path, "failed to decode PNG/JPEG", width, height);
                    }
                } else if (check < 0) {
                    port_custom_map_image_log_failure(
                        operation->file->path, "exceeds maximum dimensions", width, height);
                } else {
                    port_custom_map_image_log_failure(
                        operation->file->path, "has an invalid or unsupported PNG/JPEG header", 0, 0);
                }
            } else {
                unsigned long chunk_size = 0;
                s_cache_load_chunk *chunk = static_cast<s_cache_load_chunk *>(network_blf_buffer_reader_find_chunk(
                    operation->buffer, operation->file_size, 0x6d617069, 1, _blf_file_authentication_type_rsa, &chunk_size));
                // the chunk payload's version and size are big-endian file data, which the Xbox loads natively;
                // a little-endian host must swap them (0x59c2 would read as 0xc2590000 and reject the image)
                const long chunk_version = chunk ? (long)byte_swap_long((unsigned long)chunk->version) : 0;
                const long chunk_data_size = chunk ? (long)byte_swap_long((unsigned long)chunk->size) : 0;
                if (chunk && (long)chunk_size > 8 && chunk_data_size == (long)chunk_size - 8 &&
                    chunk_version >= 0 && chunk_version < 2) {
                    decoded = g_gui_custom_bitmap_storage_manager.load_bitmap_from_buffer(operation->destination,
                        chunk->data, chunk_data_size, operation->context);
                }
            }
            if (decoded) {
                progress = true;
                complete = true;
                operation->state = 3;
            }
#else
            unsigned long chunk_size = 0;
            s_cache_load_chunk *chunk = static_cast<s_cache_load_chunk *>(network_blf_buffer_reader_find_chunk(
                operation->buffer, operation->file_size, 0x6d617069, 1, _blf_file_authentication_type_rsa, &chunk_size));
            if (chunk && (long)chunk_size > 8 && chunk->size == (long)chunk_size - 8 &&
                chunk->version >= 0 && chunk->version < 2 &&
                g_gui_custom_bitmap_storage_manager.load_bitmap_from_buffer(operation->destination,
                    chunk->data, chunk->size, operation->context))
            {
                progress = true;
                complete = true;
                operation->state = 3;
            }
#endif
        }
    }
    long *completed = operation->completed;
    __lwsync();
    _InterlockedExchange(completed, complete);
    e_async_completion result;
    if (progress && !complete)
        result = _async_completion_retry;
    else {
        result = _async_completion_done;
#if !defined(_XBOX) || defined(__clang__)
        if (operation->capacity == k_custom_bitmap_heap_capacity && operation->buffer != 0) {
            free(operation->buffer);
            operation->buffer = 0;
            operation->capacity = 0;
        }
#endif
        if (operation->mounted)
            content_catalogue_close_all_dlc(true);
    }
    return result;
}
