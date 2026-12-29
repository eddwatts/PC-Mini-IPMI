#pragma once
#include <nvs.h>
#include <nvs_flash.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// On-demand read-only snapshot of the default NVS partition. Count actual
// allocated 32-byte entries, not just keys; never read stored values or print
// key names, credentials, tokens, fabric data or private keys.
namespace ipmi {
constexpr unsigned NVS_USAGE_MAX_NAMESPACES=32;
struct NvsNamespaceUsage {
    char name[16]{};
    unsigned keys=0;
    size_t entries=0;
    bool counted=false;
};
struct NvsUsage {
    nvs_stats_t stats{};
    NvsNamespaceUsage rows[NVS_USAGE_MAX_NAMESPACES]{};
    unsigned count=0;
    size_t accounted=0;
    bool partial=false;
    esp_err_t error=ESP_OK;
};
inline size_t nvsReserved(const nvs_stats_t& stats) {
    return stats.free_entries>stats.available_entries?stats.free_entries-stats.available_entries:0;
}
inline NvsNamespaceUsage* nvsUsageRow(NvsUsage& usage,const char* name) {
    for(unsigned i=0;i<usage.count;++i)if(!strcmp(usage.rows[i].name,name))return &usage.rows[i];
    if(usage.count>=NVS_USAGE_MAX_NAMESPACES){usage.partial=true;return nullptr;}
    auto &row=usage.rows[usage.count++];
    snprintf(row.name,sizeof(row.name),"%s",name);
    return &row;
}
inline void collectNvsUsage(NvsUsage& usage) {
    // Caller creates a zero-initialised snapshot. Iterate once to discover
    // namespaces, then query each via read-only handles. The iterator does not
    // list empty namespaces; explicitly include power history if it exists.
    usage.error=nvs_get_stats("nvs",&usage.stats);
    if(usage.error!=ESP_OK)return;
    nvs_iterator_t iterator=nullptr;
    esp_err_t status=nvs_entry_find("nvs",nullptr,NVS_TYPE_ANY,&iterator);
    while(status==ESP_OK) {
        nvs_entry_info_t info{};
        if(nvs_entry_info(iterator,&info)!=ESP_OK){usage.partial=true;break;}
        if(auto* row=nvsUsageRow(usage,info.namespace_name))++row->keys;
        status=nvs_entry_next(&iterator);
    }
    nvs_release_iterator(iterator);
    if(status!=ESP_ERR_NVS_NOT_FOUND)usage.partial=true;
    nvs_handle_t history;
    if(nvs_open("ipmi-history",NVS_READONLY,&history)==ESP_OK) {
        nvsUsageRow(usage,"ipmi-history");nvs_close(history);
    }
    for(unsigned i=0;i<usage.count;++i) {
        auto &row=usage.rows[i];
        nvs_handle_t handle;
        if(nvs_open(row.name,NVS_READONLY,&handle)!=ESP_OK){usage.partial=true;continue;}
        size_t used=0;
        const esp_err_t result=nvs_get_used_entry_count(handle,&used);
        nvs_close(handle);
        if(result!=ESP_OK){usage.partial=true;continue;}
        row.entries=used+1; // Includes this namespace's own overhead entry.
        row.counted=true;usage.accounted+=row.entries;
    }
    for(unsigned i=1;i<usage.count;++i) {
        auto row=usage.rows[i];unsigned pos=i;
        while(pos && usage.rows[pos-1].entries<row.entries){usage.rows[pos]=usage.rows[pos-1];--pos;}
        usage.rows[pos]=row;
    }
    if(usage.accounted>usage.stats.used_entries)usage.partial=true; // Concurrent SDK write.
}
}
inline void printNvsDiagnostic() {
    ipmi::NvsUsage usage{};
    ipmi::collectNvsUsage(usage);
    if(usage.error!=ESP_OK){Serial.printf("NVS_STATS_ERROR: %s\n",esp_err_to_name(usage.error));return;}
    const auto &s=usage.stats;
    Serial.printf("NVS_STATS: used=%u free=%u total=%u namespaces=%u available=%u reserved=%u\n",
        unsigned(s.used_entries),unsigned(s.free_entries),unsigned(s.total_entries),unsigned(s.namespace_count),
        unsigned(s.available_entries),unsigned(ipmi::nvsReserved(s)));
    for(unsigned i=0;i<usage.count;++i){
        const auto& row=usage.rows[i];
        if(row.counted)Serial.printf("NVS_NS: %s entries=%u keys=%u\n",row.name,unsigned(row.entries),row.keys);
        else Serial.printf("NVS_NS: %s entries=unknown keys=%u\n",row.name,row.keys);
    }
    Serial.printf("NVS_SUMMARY: accounted=%u other_or_empty=%u partial=%s\n",
        unsigned(usage.accounted),unsigned(s.used_entries>usage.accounted?s.used_entries-usage.accounted:0),usage.partial?"yes":"no");
    nvs_stats_t historyStats{};
    if(nvs_get_stats("ipmi_hist",&historyStats)==ESP_OK)
        Serial.printf("HISTORY_NVS_STATS: used=%u free=%u total=%u available=%u reserved=%u\n",
            unsigned(historyStats.used_entries),unsigned(historyStats.free_entries),unsigned(historyStats.total_entries),
            unsigned(historyStats.available_entries),unsigned(ipmi::nvsReserved(historyStats)));

}
