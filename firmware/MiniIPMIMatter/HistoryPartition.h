#pragma once
#include <esp_partition.h>
#include <nvs_flash.h>
// The stock layout remains usable for app-only upgrades; never fall back to
// writing main NVS if the dedicated partition exists but cannot initialise.
bool historyDedicated=false,historyPartitionReady=true;
void configureHistoryPartition() {
    const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,"ipmi_hist");
    historyDedicated=p!=nullptr;
    if(historyDedicated)historyPartitionReady=nvs_flash_init_partition("ipmi_hist")==ESP_OK;
}
