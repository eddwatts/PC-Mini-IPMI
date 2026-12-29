#pragma once
void sendNvsUsage() {
    if(!authorised())return;
    ipmi::NvsUsage usage{};
    ipmi::collectNvsUsage(usage);
    if(usage.error!=ESP_OK){apiError(500,"Could not read NVS statistics");return;}
    const auto &s=usage.stats;
    String out="{\"used\":"+String(unsigned(s.used_entries))+
        ",\"free\":"+String(unsigned(s.free_entries))+
        ",\"available\":"+String(unsigned(s.available_entries))+
        ",\"reserved\":"+String(unsigned(ipmi::nvsReserved(s)))+
        ",\"total\":"+String(unsigned(s.total_entries))+
        ",\"namespace_count\":"+String(unsigned(s.namespace_count))+
        ",\"other\":"+String(unsigned(s.used_entries>usage.accounted?s.used_entries-usage.accounted:0))+
        ",\"partial\":"+String(usage.partial?"true":"false")+",\"namespaces\":[";
    for(unsigned i=0;i<usage.count;++i) {
        const auto &row=usage.rows[i];if(i)out+=',';
        out+="{\"name\":"+jsonText(row.name)+",\"keys\":"+String(row.keys)+
             ",\"entries\":"+(row.counted?String(unsigned(row.entries)):String("null"))+"}";
    }
    out+="]";
    nvs_stats_t h{};
    if(nvs_get_stats("ipmi_hist",&h)==ESP_OK)
        out+=",\"history\":{\"used\":"+String(unsigned(h.used_entries))+
            ",\"total\":"+String(unsigned(h.total_entries))+
            ",\"available\":"+String(unsigned(h.available_entries))+"}";
    out+="}";
    server.send(200,"application/json",out);
}
