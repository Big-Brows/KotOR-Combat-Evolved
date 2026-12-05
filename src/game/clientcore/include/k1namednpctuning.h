// Sandbox UTC aliases are generated from k1-named-npc-sources.json.
struct NamedNpcTuning {
    int poise=-1,parry=-1,stance=-1,speed=0,recovery=25,clash=10,ammo=100;
    long long ammoTick=100000;
    bool forceOnly=false,defaultSword=false;
};
struct StoryCombatTemplate {
    std::string alias, faction, label;
    bool named, nativeDroid;
};

const StoryCombatTemplate* FindStoryCombatTemplate(CSWSCreature* actor) {
    if (!actor || !std::getenv("K1_ENGAGE_STORY"))
        return nullptr;
    const auto source = actor->m_scriptVars.GetString(CExoString("K1_ENGAGE_SOURCE"));
    std::string module = actor->m_scriptVars.GetString(CExoString("K1_ENGAGE_SOURCE_MODULE")).CStr();
    if (module.empty())
        module = g_pAppManager->m_pServerExoApp->GetModuleName().CStr();
    if (source.IsEmpty() || !strncmp(source.CStr(),"k1n",3) ||
        K1IsSandboxModule(CExoString(module.c_str())))
        return nullptr;

    static const auto templates = [] {
        std::unordered_map<std::string, StoryCombatTemplate> rows;
        C2DA table(CResRef("k1npcs"), 0);
        if (!table.Load2DArray()) return rows;
        for (int i=0; i<table.m_nRows; ++i) {
            CExoString module, source, alias, faction, label;
            int named=0, nativeDroid=0;
            if (!table.GetCExoStringEntry(i,CExoString("module"),&module) ||
                !table.GetCExoStringEntry(i,CExoString("source"),&source) ||
                !table.GetCExoStringEntry(i,CExoString("template"),&alias) ||
                !table.GetCExoStringEntry(i,CExoString("faction"),&faction) ||
                !table.GetCExoStringEntry(i,CExoString("label"),&label))
                continue;
            table.GetINTEntry(i,CExoString("named"),&named);
            table.GetINTEntry(i,CExoString("nativedroid"),&nativeDroid);
            rows.emplace(std::string(module.CStr()) + "/" + source.CStr(),
                         StoryCombatTemplate{alias.CStr(),faction.CStr(),label.CStr(),named!=0,nativeDroid!=0});
        }
        return rows;
    }();
    const auto lower=[](std::string name) {
        for (auto& c:name) if (c>='A' && c<='Z') c+=('a'-'A');
        return name;
    };
    module=lower(module);
    const std::string resource=lower(source.CStr());
    auto row=templates.find(module + "/" + resource);
    if (row==templates.end()) row=templates.find(module + "_s/" + resource);
    if (row==templates.end()) row=templates.find("global/" + resource);
    return row == templates.end() ? nullptr : &row->second;
}

const NamedNpcTuning& NamedTuning(CSWSCreature* actor) {
    static const NamedNpcTuning defaults;
    if(!actor || actor->m_bInParty)return defaults;
    const auto origin=actor->m_scriptVars.GetString(CExoString("K1_ENGAGE_SOURCE"));
    const char* templateId = origin.CStr();
    if (strncmp(templateId,"k1n",3)) {
        const auto* story = FindStoryCombatTemplate(actor);
        if (!story || !story->named) return defaults;
        templateId = story->alias.c_str();
    }
    static const struct Entry {
        const char* aliases[5];
        NamedNpcTuning settings;
    } entries[]={
    {{"k1neae94b08b4bd", "k1nd1e688af738c"}, {115, 50, -1, 100, 40}}, // Bastila
    {{"k1ncf520aea66c7"}, {-1, 20, 0}}, // Belaya
    {{"k1nffebe842a281"}, {-1, 30, 0, 0, 30}}, // Bendak Starkiller
    {{"k1nd7a6a06902a3"}, {-1, 30}}, // Brejik
    {{"k1n757c59e03647", "k1n1bbc9a956645", "k1n45cd8235c991", "k1n4b0a6873e2c0", "k1n570cc67ce63e"}, {-1, 30, 2, 0, 35, 10, 100, 50000}}, // Calo Nord
    {{"k1nbe114fb3bfa8"}, {-1, 35, -1, 0, 35, 20}}, // Chuundar
    {{"k1n1287d3938ff0"}, {-1, 35, 0}}, // Commander Dern
    {{"k1nac17d6eb4c49", "k1nf62627c3f4f8"}, {-1, 20, 2}}, // Dak Vesser
    {{"k1nf3206bd32f08", "k1n39b27804c516", "k1na309e211b6e9", "k1n1cf1758fbd9d", "k1na60e5cd90648"}, {125, 50, -1, 115, 50}}, // Darth Bandon
    {{"k1nfd3b10f55d9a", "k1nff41b4bda25a", "k1n33709aa8d141"}, {150, 60, 1, 120, 75, 25}}, // Darth Malak
    {{"k1n7f8ceeb48f37"}, {-1, 25}}, // Davik Kang
    {{"k1nf225a4400e03"}, {-1, 30, 1}}, // Dustil Onasi
    {{"k1nb99056182849", "k1n79b430051b66"}, {-1, -1, -1, 0, 25, 15}}, // Freyyr
    {{"k1na30c5f151cf8"}, {100, 20}}, // Gadon Thek
    {{"k1nf7a76ec738d5"}, {-1, -1, -1, 0, 25, 15}}, // Gorwooken
    {{"k1n9a595dc23538"}, {-1, -1, -1, 0, 25, 10, 150, 80000}}, // Hulas
    {{"k1n8b5fd9f74a64"}, {100, 20}}, // Ice
    {{"k1n7c86fda68af4"}, {-1, 25}}, // Jagi
    {{"k1nabcaa3314021"}, {-1, 40, -1, 95}}, // Jorak Uln
    {{"k1nc0ea56e06a6d"}, {100, 35}}, // Juhani
    {{"k1na7f8fc1c2577"}, {100, 20}}, // Kaeira
    {{"k1n17927e9855d2"}, {100, 20}}, // Kandon Ark
    {{"k1nd4be61d3ad40"}, {-1, 35}}, // Keeper Orsaa
    {{"k1n5666fe1d0fba"}, {-1, -1, -1, 0, 25, 10, 100, 80000}}, // Komad Fortuna
    {{"k1nd53bc92dccd2", "k1n87ae3c5f8793"}, {100, 30}}, // Lashowe
    {{"k1nd1c8910209ac"}, {100, 20}}, // Loremaster Gjarshi
    {{"k1n563c7669cdca"}, {100, 20}}, // Luo
    {{"k1nc7616af89824", "k1n8950b822ecaf"}, {100, 25}}, // Mekel
    {{"k1nd649e040d7ef"}, {-1, 35}}, // Rulan Prolik
    {{"k1n7ae9d35ef223"}, {-1, 35, 2, 110}}, // Saul Karath
    {{"k1n708855d635d2", "k1n9f34e6dfb97e"}, {100, 30}}, // Shaardan
    {{"k1n189508fee220"}, {-1, 40}}, // Sherruk
    {{"k1n7ce61459aff5"}, {-1, -1, -1, 0, 25, 10, 100, 100000, true}}, // Spirit of Ajunta Pall
    {{"k1n3e8234d65b36"}, {-1, 40, -1, 115}}, // Thalia May
    {{"k1n3368513351f4"}, {-1, 40, -1, 100}}, // The One
    {{"k1n63eb0a3531c2"}, {115, 50, -1, 115, 50}}, // Uthar Wynn
    {{"k1nf09632c74f38"}, {-1, 25}}, // Vek
    {{"k1nd522bc7fe485"}, {-1, 25, 1, 120, 25, 20, 100, 100000, false, true}}, // Vorn Daasraad
    {{"k1n3b40052d3c79"}, {-1, 35, -1, 85}}, // Warleader Garn
    {{"k1ne46c2719288f", "k1n826d2e1341d6", "k1n3e981b0a2c2b"}, {-1, 30}}, // Xor
    {{"k1nd6eeff6c8a5c"}, {-1, 40, 2, 120, 35}}, // Yuthura Ban
    {{"k1n02a86523151c"}, {-1, 30}}, // Zaerdra
    {{"k1n74e2f58215a2"}, {-1, -1, -1, 0, 25, 10, 125, 80000}}, // Zuulan Sentar
    };
    for(const auto& row:entries)for(const char* alias:row.aliases)
        if(alias && !strcmp(templateId,alias))return row.settings;
    return defaults;
}
