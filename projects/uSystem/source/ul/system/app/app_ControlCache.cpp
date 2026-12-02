#include <ul/system/app/app_ControlCache.hpp>
#include <ul/ul_Result.hpp>
#include <ul/util/util_Scope.hpp>
#include <ul/util/util_Size.hpp>
#include <queue>
#include <memory>
#include <new>
#include <cstring>
#include <unordered_map>
#include <ul/fs/fs_Stdio.hpp>

using namespace ul::util::size;

namespace ul::system::app {

    namespace {

        SetLanguage g_SystemLanguage;

        std::queue<u64> *g_PendingApplicationCacheQueue;
        ul::Mutex g_PendingApplicationCacheQueueLock;

        std::queue<u64> *g_PendingApplicationRemovalCacheQueue;
        ul::Mutex g_PendingApplicationRemovalCacheQueueLock;

        std::unordered_map<u64, ApplicationNacpMisc> *g_ApplicationCache;
        ul::Mutex g_ApplicationCacheLock;

        Thread g_ApplicationControlCacheThread;
        constexpr size_t ApplicationControlCacheThreadStackSize = 64_KB;

        constexpr size_t PerApplicationCacheUsage = sizeof(ApplicationNacpMisc) + sizeof(u64);
        constexpr double PerApplicationCacheUsageMb = PerApplicationCacheUsage / 1024.0f / 1024.0f;

        constexpr size_t LoopQueryMaxRetryCount = 50;

        void LogCacheMemoryUsage() {
            const auto total_size = PerApplicationCacheUsage * g_ApplicationCache->size();
            UL_LOG_INFO("[ApplicationControlCache] Cache memory usage: %f MB", total_size / 1024.0f / 1024.0f);
        }

        void RemoveNextApplicationCache() {
            ScopedLock lock(g_PendingApplicationRemovalCacheQueueLock);

            if(!g_PendingApplicationRemovalCacheQueue->empty()) {
                UL_LOG_INFO("[ApplicationControlCache] Pending remove applications: %zu", g_PendingApplicationRemovalCacheQueue->size());
                const auto app_id = g_PendingApplicationRemovalCacheQueue->front();
                g_PendingApplicationRemovalCacheQueue->pop();

                ScopedLock lock2(g_ApplicationCacheLock);
                const auto app_it = g_ApplicationCache->find(app_id);
                if(app_it != g_ApplicationCache->end()) {
                    g_ApplicationCache->erase(app_it);
                    UL_LOG_INFO("[ApplicationControlCache] Removed application cache for application ID 0x%016lX", app_id);
                    LogCacheMemoryUsage();
                }
                else {
                    UL_LOG_WARN("[ApplicationControlCache] Failed to remove application cache for application ID 0x%016lX, not found in cache", app_id);
                }
            }
        }

        inline Result GetApplicationControlData(const u64 app_id, NsApplicationControlData *out_data, size_t &out_icon_size) {
            size_t got_size;
            const auto rc = nsextGetApplicationControlData(NsApplicationControlSource_Storage, app_id, out_data, sizeof(*out_data), &got_size);
            if(R_SUCCEEDED(rc)) {
                UL_LOG_INFO("[ApplicationControlCache] Got from legacy NS application control data for application ID 0x%016lX", app_id);
                if(got_size < sizeof(NacpStruct) || got_size > sizeof(*out_data)) {
                    UL_LOG_WARN("[ApplicationControlCache] Invalid control data length: %zu", got_size);
                    return MAKERESULT(Module_Libnx, LibnxError_BadInput);
                }
                out_icon_size = got_size - sizeof(NacpStruct);
            }
            return rc;
        }

        bool CacheApplicationIcon(const u64 app_id, const u8 *icon_buf, const size_t icon_buf_size) {
            const auto path = fs::JoinPath(ApplicationCachePath, util::FormatProgramId(app_id) + ".jpg");
            return fs::WriteFile(path, icon_buf, icon_buf_size, true);
        }

        bool CacheApplicationNacpMetadata(const u64 app_id, const smi::sf::NacpMetadata &nacp_metadata) {
            const auto path = fs::JoinPath(ApplicationCachePath, util::FormatProgramId(app_id) + ".nacp.meta");
            return fs::WriteFile(path, &nacp_metadata, sizeof(nacp_metadata), true);
        }

        void AddNextApplicationCache() {
            u64 app_id;
            {
                ScopedLock lock(g_PendingApplicationCacheQueueLock);
                if(g_PendingApplicationCacheQueue->empty()) return;
                app_id = g_PendingApplicationCacheQueue->front();
                g_PendingApplicationCacheQueue->pop();
            }

            // Keep service calls and SD writes outside the shared lookup lock.
            std::unique_ptr<NsApplicationControlData> control_data(new(std::nothrow) NsApplicationControlData{});
            if(!control_data) {
                UL_LOG_WARN("[ApplicationControlCache] Insufficient memory for title metadata");
                return;
            }
            ApplicationNacpMisc nacp_misc{};
            size_t icon_size = 0;
            for(unsigned tries = 1; tries <= 50; ++tries) {
                const auto start_tick = armGetSystemTick();
                const auto rc = GetApplicationControlData(app_id, control_data.get(), icon_size);
                const auto end_tick = armGetSystemTick();
                const auto elapsed_time_ms = armTicksToNs(end_tick - start_tick) / 1'000'000;
                if(R_FAILED(rc)) {
                    UL_LOG_WARN("[ApplicationControlCache] Failed to get control data for application ID 0x%016lX: %s (elapsed time: %ld ms)", app_id, util::FormatResultDisplay(rc).c_str(), elapsed_time_ms);
                    if(tries == 50 || rc == MAKERESULT(Module_Libnx, LibnxError_BadInput)) {
                        UL_LOG_WARN("[ApplicationControlCache] Failed to get control data for application ID 0x%016lX after %u tries, giving up", app_id, tries);
                        ScopedLock lock(g_ApplicationCacheLock);
                        g_ApplicationCache->erase(app_id);
                        break;
                    }
                }
                else {
                    UL_LOG_WARN("[ApplicationControlCache] Got control data for application ID 0x%016lX (elapsed time: %ld ms), icon size: %zu bytes", app_id, elapsed_time_ms, icon_size);

                    smi::sf::NacpMetadata meta = {};
                    NacpLanguageEntry *langentry = nullptr;
                    nacpGetLanguageEntry(&control_data->nacp, &langentry);
                    if(langentry == nullptr) {
                        UL_LOG_WARN("[ApplicationControlCache] Failed to get language entry for application ID 0x%016lX, cannot cache", app_id);
                        ScopedLock lock(g_ApplicationCacheLock);
                        g_ApplicationCache->erase(app_id);
                        break;
                    }
                    memcpy(meta.name, langentry->name, sizeof(meta.name));
                    memcpy(meta.author, langentry->author, sizeof(meta.author));
                    memcpy(meta.display_version, control_data->nacp.display_version, sizeof(meta.display_version));

                    // Cache icon + NACP
                    if(!CacheApplicationNacpMetadata(app_id, meta)) {
                        UL_LOG_WARN("[ApplicationControlCache] Failed to cache NACP for application ID 0x%016lX", app_id);
                    }
                    else if(!CacheApplicationIcon(app_id, control_data->icon, icon_size)) {
                        UL_LOG_WARN("[ApplicationControlCache] Failed to cache icon for application ID 0x%016lX", app_id);
                    }
                    else {
                        UL_LOG_INFO("[ApplicationControlCache] Made NACP + icon cache for application ID 0x%016lX (icon size: %zu bytes)", app_id, icon_size);
                    }

                    // Populate our misc cache
                    memcpy(nacp_misc.display_version, control_data->nacp.display_version, sizeof(nacp_misc.display_version));
                    nacp_misc.video_capture = control_data->nacp.video_capture;
                    nacp_misc.save_data_owner_id = control_data->nacp.save_data_owner_id;
                    nacp_misc.user_account_save_data_size = control_data->nacp.user_account_save_data_size;
                    nacp_misc.user_account_save_data_journal_size = control_data->nacp.user_account_save_data_journal_size;
                    nacp_misc.device_save_data_size = control_data->nacp.device_save_data_size;
                    nacp_misc.device_save_data_journal_size = control_data->nacp.device_save_data_journal_size;
                    nacp_misc.temporary_storage_size = control_data->nacp.temporary_storage_size;
                    nacp_misc.cache_storage_size = control_data->nacp.cache_storage_size;
                    nacp_misc.cache_storage_journal_size = control_data->nacp.cache_storage_journal_size;
                    nacp_misc.bcat_delivery_cache_storage_size = control_data->nacp.bcat_delivery_cache_storage_size;
                    UL_LOG_INFO("[ApplicationControlCache] Added application misc cache for application ID 0x%016lX (elapsed time: %ld ms)", app_id, elapsed_time_ms);
                    ScopedLock lock(g_ApplicationCacheLock);
                    (*g_ApplicationCache)[app_id] = nacp_misc;
                    LogCacheMemoryUsage();
                    break;
                }

                svcSleepThread(10'000'000);
            }
        }

        void ApplicationControlCacheMain(void*) {
            UL_LOG_INFO("[ApplicationControlCache] alive!");

            while(true) {
                RemoveNextApplicationCache();
                AddNextApplicationCache();

                svcSleepThread(10'000'000);
            }
        }

    }

    void InitializeControlCache(const std::vector<NsExtApplicationRecord> &records) {
        fs::CreateDirectory(ApplicationCachePath);

        UL_RC_ASSERT(setInitialize());
        u64 lang_code;
        UL_RC_ASSERT(setGetSystemLanguage(&lang_code));
        UL_RC_ASSERT(setMakeLanguage(lang_code, &g_SystemLanguage));
        setExit();

        UL_RC_ASSERT(ncmInitialize());

        UL_LOG_INFO("[ApplicationControlCache] Initializing control cache with %zu records (cache usage per application: %f MB)", records.size(), PerApplicationCacheUsageMb);

        g_PendingApplicationCacheQueue = new std::queue<u64>();
        g_PendingApplicationRemovalCacheQueue = new std::queue<u64>();
        g_ApplicationCache = new std::unordered_map<u64, ApplicationNacpMisc>();

        for(const auto &record : records) {
            g_PendingApplicationCacheQueue->push(record.id);
        }

        UL_RC_ASSERT(threadCreate(&g_ApplicationControlCacheThread, ApplicationControlCacheMain, nullptr, nullptr, ApplicationControlCacheThreadStackSize, 0x1F, -2));
        UL_RC_ASSERT(threadStart(&g_ApplicationControlCacheThread));
    }

    void RequestCacheApplication(const u64 app_id) {
        ScopedLock lock(g_PendingApplicationCacheQueueLock);
        g_PendingApplicationCacheQueue->push(app_id);
    }

    void RequestRemoveApplicationCache(const u64 app_id) {
        ScopedLock lock(g_PendingApplicationRemovalCacheQueueLock);
        g_PendingApplicationRemovalCacheQueue->push(app_id);
    }

    bool QueryApplicationNacpMisc(const u64 app_id, ApplicationNacpMisc &out_nacp_misc) {
        ScopedLock lock(g_ApplicationCacheLock);

        const auto app_it = g_ApplicationCache->find(app_id);
        if(app_it != g_ApplicationCache->end()) {
            out_nacp_misc = app_it->second;
            return true;
        }

        return false;
    }

    bool LoopQueryApplicationNacpMisc(const u64 app_id, ApplicationNacpMisc &out_nacp_misc) {
        u32 i = 0;
        while(true) {
            if(QueryApplicationNacpMisc(app_id, out_nacp_misc)) {
                return true;
            }
            else {
                UL_LOG_WARN("Failed to query misc NACP fields for application ID 0x%016lX!", app_id);
                i++;
                if(i >= LoopQueryMaxRetryCount) {
                    UL_LOG_WARN("Max retry count reached for application ID 0x%016lX!", app_id);
                    return false;
                }
            }

            svcSleepThread(10'000'000);
        }
    }

}
