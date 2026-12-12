#pragma once
#include "k1sandboxpadscroll.h"

#include "k1sandboxmodule.h"
#include "nwscreature.h"
#include "nwsarea.h"
#include "nwsitem.h"
#include "nwsmodule.h"
#include "nwsplaceable.h"
#include "nwsrules.h"
#include "partytables.h"
#include "nwscriptconst.h"
#include "swguidialog.h"
#include "swguiupgrade.h"
#include "swguiingameequip.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <vector>

void EnableMouseCameraRotateToggle(bool enabled, int mode);

namespace {
constexpr const char* DuneConsoleTag = "k45_gen_computer";
constexpr const char* DuneChestTag = "k45_gen_assdroid_bin";
constexpr const char* DuneBenchTag = "sbdbench";

struct DuneItem {
    CResRef ref;
    CExoString name;
    CExoString templateName;
    int category;
    CResRef icon;
};

enum ItemCategory { Weapons, Armor, Headgear, Gloves, Implants, Belts, Shields,
    Stims, Grenades, Mines, Medical, Other, Upgrades };
constexpr const char* DuneCategories[] = {"Weapons", "Armor and Robes", "Headgear", "Gloves",
    "Implants", "Belts", "Shields / Armbands", "Stims", "Grenades", "Mines",
    "Medical and Repair", "Other Equipment", "Upgrade Components"};

int DuneCategory(int id, const CSWBaseItem& base, const std::string& templateName)
{
    if (id == BASE_ITEM_LIGHTSABER_CRYSTALS ||
        templateName.compare(0, 11, "g_i_upgrade") == 0)
        return Upgrades;
    if (id >= BASE_ITEM_FRAGMENTATION_GRENADES && id <= BASE_ITEM_ION_GRENADE)
        return Grenades;
    if (id == BASE_ITEM_ADRENALINE || id == BASE_ITEM_COMBAT_SHOTS)
        return Stims;
    if (id == BASE_ITEM_TRAP_KIT)
        return Mines;
    if (id == BASE_ITEM_MEDICAL_EQUIPMENT || id == BASE_ITEM_DROID_REPAIR_EQUIPMENT)
        return Medical;
    if (!base.m_nEquipableSlots)
        return -1;
    if (base.m_weaponWieldType)
        return Weapons;
    if ((base.m_nEquipableSlots & (1 << INVENTORY_SLOT_BODY)) ||
        (id >= BASE_ITEM_DROID_LIGHT_PLATING && id <= BASE_ITEM_DROID_HEAVY_PLATING))
        return Armor;
    if (id == BASE_ITEM_MASK) return Headgear;
    if (id == BASE_ITEM_GAUNTLETS) return Gloves;
    if (id >= BASE_ITEM_IMPLANT_1 && id <= BASE_ITEM_IMPLANT_3) return Implants;
    if (id == BASE_ITEM_BELT) return Belts;
    if (id == BASE_ITEM_FOREARM_BANDS || id == BASE_ITEM_DROID_SHIELD) return Shields;
    return Other;
}

std::vector<DuneItem> ReadDuneItems()
{
    std::vector<DuneItem> items;
    for (const char* catalogName : {"sbdcatalog", "k1moditems"}) {
        const CResRef catalog(catalogName);
        auto* resource = g_pExoResMan->GetResObject(catalog, RESTYPE_TXT);
        if (!resource) {
            if (!g_pExoResMan->Exists(catalog, RESTYPE_TXT, static_cast<unsigned int*>(nullptr)))
                continue;
            resource = new CRes;
            g_pExoResMan->SetResObject(catalog, RESTYPE_TXT, resource);
        }
        const auto* bytes = static_cast<const char*>(resource->Demand());
        const std::string text = bytes && resource->GetSize() > 0
            ? std::string(bytes, resource->GetSize()) : std::string();
        if (bytes)
            resource->Release();
        g_pExoResMan->ReleaseResObject(resource);

        std::istringstream input(text);
        for (std::string row; std::getline(input, row);) {
            std::istringstream fields(row);
            std::string ref, id, strref, inlineName, templateName;
            if (!std::getline(fields, ref, '|') || !std::getline(fields, id, '|') ||
                !std::getline(fields, strref, '|'))
                continue;
            std::getline(fields, inlineName, '|');
            if (!std::getline(fields, templateName))
                templateName = ref;
            const int baseId = std::atoi(id.c_str());
            const auto* base = g_pRules->GetBaseItem(baseId);
            if (!base)
                continue;
            const int category = DuneCategory(baseId, *base, templateName);
            if (category < 0)
                continue;
            CExoString name(inlineName.c_str());
            const int textId = std::atoi(strref.c_str());
            if (name.IsEmpty() && textId >= 0)
                name = g_pTlkTable->GetSimpleString(textId);
            if (name.IsEmpty())
                name = CExoString(ref.c_str());
            const CResRef itemRef(ref.c_str());
            const DuneItem entry{itemRef, name, CExoString(templateName.c_str()), category, CResRef()};
            const auto existing = std::find_if(items.begin(), items.end(), [&](const DuneItem& item) {
                return item.ref == itemRef;
            });
            if (existing == items.end()) items.push_back(entry);
            else *existing = entry;
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const DuneItem& a, const DuneItem& b) {
        return std::strcmp(a.name.CStr(), b.name.CStr()) < 0;
    });
    for (size_t first = 0; first < items.size();) {
        size_t last = first + 1;
        while (last < items.size() && items[last].name == items[first].name)
            ++last;
        if (last - first > 1) {
            for (size_t i = first; i < last; ++i) {
                auto& item = items[i];
                item.name = item.name + CExoString(" - ") + item.templateName;
            }
        }
        first = last;
    }
    return items;
}

int StockDuneChest(CSWSPlaceable& chest, const CResRef& ref, int quantity)
{
    int stocked = 0;
    while (stocked < quantity) {
        auto* item = new CSWSItem(OBJECT_INVALID);
        if (!item->LoadFromTemplate(ref)) {
            delete item;
            break;
        }
        const auto* base = item->GetBaseItem();
        const int stack = std::min(quantity - stocked, std::max(1, int(base->m_nStacking)));
        item->m_stackCount = stack;
        item->m_nUpgrades = 0;
        if (!chest.m_pItemRepository->AddItem(&item, 1, 0, 1)) {
            delete item;
            break;
        }
        if (item)
            item->SetPossessor(chest.m_objectId, 1, 1, OBJECT_INVALID);
        stocked += stack;
    }
    return stocked;
}

int DuneChestItems(CSWSPlaceable& chest)
{
    int total = 0;
    auto* inventory = chest.m_pItemRepository;
    for (unsigned int i = 0; inventory && i < inventory->ItemListGetCount(); ++i) {
        if (auto* item = inventory->ItemListGetItem(i))
            total += item->m_stackCount;
    }
    return total;
}

class DuneItemMenu final : public CSWGuiPanel {
public:
    explicit DuneItemMenu(CSWGuiManager* manager, unsigned long long chest)
        : CSWGuiPanel(manager), m_items(ReadDuneItems()), m_chest(chest),
          m_previousInput(g_pAppManager->m_pClientExoApp->GetInputClass())
    {
        StartLoadFromLayout(CResRef("optionsmain"), 1, 1, 1);
        InitControl(m_style, CExoString("BTN_GAMEPLAY"), 1, 1, 0, 0, 0);
        StopLoadFromLayout();
        ScaleExtentForResolution();
        m_style.m_tail.bVisible = 0;
        const float scale = g_SDL_mode.h / 768.0f;
        const int center = m_extent.w / 2;
        const auto rect = [&](int x, int y, int width, int height) {
            return CSWGuiExtent(center + int(x * scale), int(y * scale),
                                int(width * scale), int(height * scale));
        };
        CSWGuiTextParams text;
        const auto& style = m_style.m_text.m_params;
        text.SetBaseFont(CResRef(style.m_szBaseFont));
        text.SetFont(style.m_resRefFont);
        text.SetDefaultColor(style.m_defaultColor);
        text.SetAlignment(SWGUIALIGN_CENTER | SWGUIALIGN_MIDDLE);
        const CSWGuiBorderParams plain(CResRef(), CResRef(), CResRef(), 0, 0, 0, Vector(1, 1, 1), 0);
        const auto label = [&](CSWGuiLabel& control, const char* caption, const CSWGuiExtent& box) {
            text.SetText(CExoString(caption));
            control.Initialize(box, text, plain, 1.f);
            control.m_tail.bIgnoreMouse = true;
            AddControl(&control);
        };
        const auto button = [&](Action action, const char* caption, const CSWGuiExtent& box) {
            text.SetText(CExoString(caption));
            auto& control = m_buttons[action];
            control.Initialize(box, text, m_style.m_border.m_params, m_style.m_borderHilight.m_params);
            control.AddEvent(INPUTEVENT_GUI_A, this,
                static_cast<void (CSWGuiObject::*)(CSWGuiControl*)>(&DuneItemMenu::Click));
            AddControl(&control);
        };
        label(m_title, "Equipment Console", rect(-245, 68, 490, 29));
        label(m_quantityLabel, "Quantity", rect(-79, 659, 158, 39));
        label(m_status, "", rect(-245, 715, 490, 43));
        button(Less, "-", rect(-108, 663, 28, 30));
        button(More, "+", rect(80, 663, 28, 30));
        button(Deposit, "Place in Chest", rect(124, 656, 220, 42));
        button(Back, "Back", rect(-344, 656, 110, 42));
        for (auto* caption : {&m_quantityLabel.m_text, &m_buttons[Less].m_text,
                              &m_buttons[More].m_text}) {
            if (caption->m_pString) {
                caption->m_pString->SetFontScale(.8f * 1.3f * scale);
                caption->WrapString();
            }
        }

        const CSWGuiBorderParams frame(CResRef("boxline1"), CResRef("boxline2"),
            CResRef("blackfill"), 2, 6, 1.f, Vector(1, 1, 1), 9);
        const auto list = [&](CSWGuiListBox& box, int x, int width) {
            box.Initialize(rect(x, 100, width, 552), frame, int(4 * scale));
            box.SetSelectOnLeftClick(1);
            CSWGuiExtent bar(0, 0, int(18 * scale), int(552 * scale));
            box.InitializeScrollBar(bar, frame, CResRef("uparrow"), CResRef("bluefill"), 0);
            box.AddEvent(SWGUIEVENT_SELECTION_CHANGED, this,
                static_cast<void (CSWGuiObject::*)(CSWGuiControl*)>(&DuneItemMenu::SelectRow));
            AddControl(&box);
        };
        list(m_categories, -365, 245);
        list(m_itemList, -110, 475);
        CExoArrayList<CSWGuiControl*> categories;
        for (const char* category : DuneCategories) {
            auto* row = new CSWGuiButton;
            text.SetText(CExoString(category));
            row->Initialize(CSWGuiExtent(0, 0, int(210 * scale), int(39 * scale)), text,
                            m_style.m_border.m_params, m_style.m_borderHilight.m_params);
            categories.Add(row);
        }
        m_categories.AddControls(categories, 1, 0, 1);
        m_categories.SetSelectedControl(0, 0);
        m_categories.SetMoveToControl(3, &m_itemList);
        m_itemList.SetMoveToControl(1, &m_categories);
        m_categories.SetMoveToControl(2, &m_buttons[Back]);
        m_buttons[Back].SetMoveToControl(0, &m_categories);
        m_buttons[Deposit].SetMoveToControl(0, &m_itemList);
        Link(Back, 3, Less);
        Link(Less, 3, More);
        Link(More, 3, Deposit);
        SelectCategory();
        SetActiveControl(&m_categories, 0);
        if (std::getenv("K1_SANDBOX_MENU_TEST"))
            fprintf(stderr, "K1_SANDBOX_DUNE_CATALOG items=%zu\n", m_items.size());
    }

    void OnPanelAdded() override
    {
        EnableMouseCameraRotateToggle(false, 0);
        g_pAppManager->m_pClientExoApp->SetInputClass(INPUTCLASS_GUI, 1);
        CSWGuiPanel::OnPanelAdded();
    }

    void OnPanelRemoved() override
    {
        auto* client = g_pAppManager->m_pClientExoApp;
        if (client->GetInputClass() == INPUTCLASS_GUI)
            client->SetInputClass(m_previousInput, 1);
        CSWGuiPanel::OnPanelRemoved();
        if (std::getenv("K1_SANDBOX_DUNE_PROBE")) {
            auto* server = g_pAppManager->m_pServerExoApp;
            auto* chest = server ? server->GetPlaceableByGameObjectID(m_chest) : nullptr;
            if (chest && DuneChestItems(*chest)) {
                chest->OpenInventory(server->GetPlayerCreatureId(), 0);
                fprintf(stderr, "K1_SANDBOX_DUNE_CHEST opened total=%d\n", DuneChestItems(*chest));
            }
        }
    }

    void HandleInputEvent(int action, int value) override
    {
        auto* focus=GetActiveControl();
        if(value && K1ControllerPointerActive()) {
            if(action==INPUTEVENT_GUI_LEFT_SHOULDER || action==INPUTEVENT_GUI_RIGHT_SHOULDER) {
                const Action footer[]={Back,Less,More,Deposit};
                const int step=action==INPUTEVENT_GUI_RIGHT_SHOULDER?1:-1;
                int index=step>0?3:0;
                for(int i=0;i<4;++i) if(focus==&m_buttons[footer[i]]) index=i;
                if(focus==&m_categories || focus==&m_itemList) m_footerReturn=focus;
                do {index=(index+step+4)%4;} while(!m_buttons[footer[index]].m_tail.bEnabled);
                SetActiveControl(&m_buttons[footer[index]],1);
                return;
            }
            if(action==INPUTEVENT_GUI_A && focus==&m_categories) {
                if(m_categories.m_nSelectedIndex>=0 && m_categories.m_nSelectedIndex!=m_category) {
                    m_category=m_categories.m_nSelectedIndex;
                    SelectCategory();
                }
                if(!m_choices.empty()) SetActiveControl(&m_itemList,1);
                return;
            }
            if(action==INPUTEVENT_GUI_A && focus==&m_itemList && !m_choices.empty()) {
                SelectRow(&m_itemList);
                m_footerReturn=&m_itemList;
                SetActiveControl(&m_buttons[Deposit],1);
                return;
            }
            if(action==INPUTEVENT_GUI_B && focus!=&m_categories) {
                SetActiveControl(focus==&m_itemList?&m_categories:m_footerReturn,1);
                return;
            }
        }
        if (value && (action == INPUTEVENT_GUI_B || action == INPUTEVENT_GUI_BACK)) {
            SetToBeDeleted(1);
            return;
        }
        CSWGuiPanel::HandleInputEvent(action, value);
    }

    void Update(float delta) override {
        CSWGuiPanel::Update(delta);
        m_padScroll.Update(*this,m_categories,m_itemList);
    }

private:
    enum Action { Less, More, Deposit, Back, Count };
    CSWGuiButton m_style, m_buttons[Count];
    CSWGuiLabel m_title, m_quantityLabel, m_status;
    CSWGuiListBox m_categories, m_itemList;
    K1SandboxPadScroll m_padScroll;
    CSWGuiControl* m_footerReturn=&m_itemList;
    std::vector<DuneItem> m_items;
    std::vector<const DuneItem*> m_choices;
    unsigned long long m_chest;
    int m_previousInput;
    int m_category = 0;
    int m_selected = 0;
    int m_quantity = 1;

    void Link(Action from, int direction, Action to)
    {
        m_buttons[from].SetMoveToControl(direction, &m_buttons[to]);
        m_buttons[to].SetMoveToControl((direction + 2) % 4, &m_buttons[from]);
    }

    void SelectCategory()
    {
        CExoArrayList<CSWGuiControl*> rows;
        m_choices.clear();
        for (auto& item : m_items) {
            if (item.category != m_category) continue;
            m_choices.push_back(&item);
            if (!item.icon.IsValid()) {
                CSWSItem preview(OBJECT_INVALID);
                if (preview.LoadFromTemplate(item.ref)) item.icon = preview.GetIcon();
                if (!item.icon.IsValid()) item.icon = CResRef("inone");
            }
            auto* row = new CSWGuiInGameItemEntry;
            row->Initialize(m_style.m_text, m_style.m_border, m_style.m_borderHilight,
                m_itemList.m_innerExtent.w - 2 * m_itemList.m_nPadding, 0);
            row->SetItem(OBJECT_INVALID, 0, 0);
            row->m_text.m_params.SetText(item.name);
            row->m_borderIcon.m_params.SetFillImage(item.icon, 0);
            rows.Add(row);
        }
        m_selected = 0;
        m_itemList.AddControls(rows, 1, 0, 1);
        if (!m_choices.empty()) m_itemList.SetSelectedControl(0, 0);
        m_status.m_text.m_params.SetText(CExoString(m_choices.empty() ? "No items" : ""));
        Refresh();
    }

    void SelectRow(CSWGuiControl* control)
    {
        if (control == &m_categories && !K1ControllerPointerActive() && m_categories.m_nSelectedIndex >= 0 &&
            m_categories.m_nSelectedIndex != m_category) {
            m_category = m_categories.m_nSelectedIndex;
            SelectCategory();
        } else if (control == &m_itemList && m_itemList.m_nSelectedIndex >= 0 &&
                   m_itemList.m_nSelectedIndex < static_cast<int>(m_choices.size())) {
            m_selected = m_itemList.m_nSelectedIndex;
            Refresh();
        }
    }

    void Refresh()
    {
        CExoString quantity;
        quantity.Format(const_cast<char*>("Quantity %d"), m_quantity);
        m_quantityLabel.m_text.m_params.SetText(quantity);
        m_buttons[Deposit].SetEnabled(!m_choices.empty());
    }

    void Click(CSWGuiControl* control)
    {
        if (!control->m_tail.nCurrentEventArg)
            return;
        if (control == &m_buttons[Back]) {
            SetToBeDeleted(1);
        } else if (control == &m_buttons[Less] || control == &m_buttons[More]) {
            m_quantity = std::max(1, std::min(99, m_quantity + (control == &m_buttons[More] ? 1 : -1)));
            Refresh();
        } else if (control == &m_buttons[Deposit] && !m_choices.empty()) {
            SelectRow(&m_itemList);
            auto* chest = g_pAppManager->m_pServerExoApp->GetPlaceableByGameObjectID(m_chest);
            const int added = chest && chest->m_pItemRepository
                ? StockDuneChest(*chest, m_choices[m_selected]->ref, m_quantity) : 0;
            CExoString status;
            status.Format(const_cast<char*>("%d of %d placed in chest"), added, m_quantity);
            m_status.m_text.m_params.SetText(status);
            if (std::getenv("K1_SANDBOX_MENU_TEST"))
                fprintf(stderr, "K1_SANDBOX_DUNE_DEPOSIT requested=%d added=%d total=%d item=%s row=%d\n",
                        m_quantity, added, chest ? DuneChestItems(*chest) : 0,
                        m_choices[m_selected]->ref.GetResRefStr(), m_selected);
        }
    }
};

class DuneConsole final : public CSWGuiDialogComputer {
public:
    DuneConsole(CSWGuiManager* manager, unsigned long long chest)
        : CSWGuiDialogComputer(manager), m_chest(chest),
          m_previousInput(g_pAppManager->m_pClientExoApp->GetInputClass())
    {
        SetType(0);
        Show(Main, "Sandbox Console");
    }

    void OnPanelAdded() override
    {
        g_pAppManager->m_pClientExoApp->SetInputClass(INPUTCLASS_GUI, 1);
        CSWGuiDialogComputer::OnPanelAdded();
    }

    void OnPanelRemoved() override
    {
        auto* client = g_pAppManager->m_pClientExoApp;
        if (client->GetInputClass() == INPUTCLASS_GUI)
            client->SetInputClass(m_previousInput, 1);
        CSWGuiDialogComputer::OnPanelRemoved();
        if (m_openItems)
            m_pGuiManager->AddPanel(new DuneItemMenu(m_pGuiManager, m_chest), 3, 1);
    }

    void HandleInputEvent(int action, int value) override
    {
        if (value && (action == INPUTEVENT_GUI_B || action == INPUTEVENT_GUI_BACK)) {
            GoBack();
            return;
        }
        CSWGuiDialogComputer::HandleInputEvent(action, value);
    }

    void Update(float elapsed) override
    {
        CSWGuiDialogComputer::Update(elapsed);
        if (!std::getenv("K1_SANDBOX_MENU_TEST"))
            return;
        int x, y;
        GetLocalMouseCoords(&x, &y);
        if (x == m_mouseX && y == m_mouseY)
            return;
        m_mouseX = x;
        m_mouseY = y;
        int row = -1;
        if (!CSWGuiDialog::m_listBox.HitCheckMouseLocal(&row))
            row = -1;
        fprintf(stderr, "K1_SANDBOX_TERMINAL_POINTER x=%d y=%d row=%d\n", x, y, row);
    }

    int SelectReply(int reply) override
    {
        if (reply < 0 || reply >= m_replyCount || m_openItems)
            return 0;
        if (reply == m_replyCount - 1) {
            GoBack();
        } else if (m_page == Main) {
            if (reply == 0)
                Show(Jedi, "Choose a Jedi class. Changing it preserves levels and existing choices, which can affect your build.");
            else if (reply == 1)
                Show(Alignment, "Choose your alignment.");
            else if (reply == 2) {
                m_openItems = true;
                SetToBeDeleted(1);
            } else
                Show(Companions, "Choose a companion.");
        } else if (m_page == Companions) {
            m_companion = reply;
            Show(Companion, "Revert companion level");
        } else if (m_page == Companion) {
            auto* party = g_pAppManager->m_pServerExoApp->GetPartyTable();
            const int level = party->RevertSandboxCompanion(m_companion, reply == 1);
            CExoString message("Companion is unavailable.");
            if (level >= 0)
                message.Format(const_cast<char*>("Revert companion level\nCurrent level %d"), level);
            Show(Companion, message.CStr());
        } else {
            ApplyChoice(reply);
        }
        return 1;
    }

private:
    enum Page { Main, Jedi, Alignment, Companions, Companion };
    Page m_page = Main;
    unsigned long long m_chest;
    int m_previousInput;
    bool m_openItems = false;
    int m_replyCount = 0;
    int m_companion = 0;
    int m_mouseX = -1, m_mouseY = -1;

    void GoBack()
    {
        if (m_page == Main)
            SetToBeDeleted(1);
        else if (m_page == Companion)
            Show(Companions, "Choose a companion.");
        else
            Show(Main, "Sandbox Console");
    }

    void Show(Page page, const char* message)
    {
        const std::initializer_list<const char*> labels[] = {
            {"Jedi Class", "Alignment", "Items", "Companions", "Exit"},
            {"Jedi Guardian", "Jedi Sentinel", "Jedi Consular", "Back"},
            {"Light", "Dark", "Neutral", "Back"},
            {"Bastila", "Canderous", "Carth", "HK-47", "Jolee", "Juhani",
             "Mission", "T3-M4", "Zaalbar", "Back"},
            {"Revert to previous level", "Complete reset", "Back"},
        };
        m_page = page;
        CExoString replies[10];
        unsigned int ids[10];
        m_replyCount = 0;
        for (const auto* label : labels[page]) {
            replies[m_replyCount] = CExoString(label);
            ids[m_replyCount] = m_replyCount;
            ++m_replyCount;
        }
        SetDialogMessage(CExoString(message));
        SetReplies(m_replyCount, replies, ids, 0, 1);
        if (std::getenv("K1_SANDBOX_MENU_TEST")) {
            CSWGuiExtent bounds;
            GetExtentAccountingForPanelOffset(&bounds);
            const auto& list = CSWGuiDialog::m_listBox;
            fprintf(stderr, "K1_SANDBOX_TERMINAL page=%d panel=%d,%d replies=%d,%d,%d,%d row=%d\n",
                    page, bounds.x, bounds.y, list.m_extent.x, list.m_extent.y,
                    list.m_extent.w, list.m_extent.h, m_replyLabels[0].m_extent.h);
        }
    }

    void ApplyChoice(int reply)
    {
        auto* server = g_pAppManager->m_pServerExoApp;
        auto* player = server->GetPlayerCreature();
        if (!player || !K1IsSandboxModule(server->GetModuleName()))
            return;
        auto* stats = player->m_pStats;
        if (m_page == Jedi) {
            const unsigned char classes[] = {
                CSWClass::CCLASS_JEDIGUARDIAN, CSWClass::CCLASS_JEDISENTINEL, CSWClass::CCLASS_JEDICONSULAR
            };
            const auto chosen = classes[reply];
            if (stats->m_numClasses == 1)
                stats->AddClass(chosen, 0);
            else {
                stats->SetClass(1, chosen);
                player->UpdatePureGoodEvilPowers();
            }
            stats->UpdateCombatInformation();
            if (std::getenv("K1_SANDBOX_MENU_TEST"))
                fprintf(stderr, "K1_SANDBOX_DUNE_JEDI class=%u level=%u xp=%u\n",
                        stats->GetClass(1), stats->GetClassLevel(1, 0), stats->m_nExperience);
            Show(Main, "Jedi class updated.");
        } else {
            constexpr short values[] = {100, 0, 50};
            stats->ModifyAlignment(values[reply] - stats->m_nAlignment);
            if (std::getenv("K1_SANDBOX_MENU_TEST"))
                fprintf(stderr, "K1_SANDBOX_DUNE_ALIGNMENT value=%d\n", stats->m_nAlignment);
            Show(Main, "Alignment updated.");
        }
    }
};
}

bool K1SandboxUseStation(unsigned long long object, unsigned long long caller)
{
    auto* server = g_pAppManager->m_pServerExoApp;
    auto* module = server->GetModule();
    if (!module || !K1IsSandboxModule(server->GetModuleName()) ||
        caller != server->GetPlayerCreatureId())
        return false;
    auto* client = g_pAppManager->m_pClientExoApp;
    if (object == module->FindObjectByTagOrdinal(CExoString(DuneBenchTag), 0)) {
        auto* gui = client->GetInGameGui();
        gui->ShowUpgradeScreen(OBJECT_INVALID);
        if (std::getenv("K1_SANDBOX_DUNE_BENCH_PROBE")) {
            const auto* panel = static_cast<CSWGuiUpgradeSelection*>(gui->m_pUpgradeScreenPanel);
            fprintf(stderr, "K1_SANDBOX_DUNE_BENCH open=%d available=%d\n", panel != nullptr,
                    panel ? std::count(panel->m_abAvailable, panel->m_abAvailable + 4, 1) : 0);
        }
        return true;
    }
    if (object != module->FindObjectByTagOrdinal(CExoString(DuneConsoleTag), 0))
        return false;
    auto* manager = client->GetSWGuiManager();
    const auto chest = module->FindObjectByTagOrdinal(CExoString(DuneChestTag), 0);
    if (manager && chest != OBJECT_INVALID && client->GetInputClass() != INPUTCLASS_GUI)
        manager->AddPanel(new DuneConsole(manager, chest), 3, 1);
    return true;
}

void K1SandboxSetupStations()
{
    static CExoString lastModule;
    static unsigned long long lastArea = OBJECT_INVALID;
    static Vector lastAttempt;
    auto* server = g_pAppManager->m_pServerExoApp;
    const auto name = server ? server->GetModuleName() : CExoString();
    if (!K1IsSandboxModule(name) || name == "k1sbdune") {
        lastArea = OBJECT_INVALID;
        return;
    }
    auto* module = server->GetModule();
    auto* player = server->GetPlayerCreature();
    auto* area = player ? static_cast<CSWSArea*>(player->GetArea()) : nullptr;
    if (!module || !area) {
        lastArea = OBJECT_INVALID;
        return;
    }

    const char* tags[] = {DuneConsoleTag, DuneChestTag, DuneBenchTag};
    const char* templates[] = {"sbdconsole", "sbdchest", "sbdbench"};
    if (module->FindObjectByTagOrdinal(CExoString(DuneBenchTag), 0) != OBJECT_INVALID)
        return;
    const Vector origin = player->m_position;
    const auto delta = origin - lastAttempt;
    if (lastModule == name && lastArea == area->m_objectId &&
        delta.x * delta.x + delta.y * delta.y + delta.z * delta.z < 1.f)
        return;
    lastModule = name;
    lastArea = area->m_objectId;
    lastAttempt = origin;
    const auto orientation = player->m_orientation;
    const float heading = std::atan2(orientation.y, orientation.x);
    std::vector<Vector> occupied;
    for (int i = 0; i < 3; ++i) {
        const auto id = module->FindObjectByTagOrdinal(CExoString(tags[i]), 0);
        if (auto* prior = server->GetPlaceableByGameObjectID(id)) {
            occupied.push_back(prior->m_position);
            continue;
        }
        Vector position;
        bool found = false;
        for (float distance : {2.5f, 3.5f, 4.5f, 1.65f, 6.f}) {
            for (float offset : {1.57f, -1.57f, .8f, -.8f, 0.f, 2.35f, -2.35f, 3.14f}) {
                const float direction = heading + offset;
                Vector candidate = origin + Vector(std::cos(direction), std::sin(direction), 0) * distance;
                candidate.z = area->ComputeHeight(candidate, 1, nullptr);
                const float dz = std::fabs(candidate.z - origin.z);
                if (dz > 1.25f || !area->PositionWalkable(candidate) ||
                    std::any_of(occupied.begin(), occupied.end(), [&](const Vector& other) {
                        const auto delta = candidate - other;
                        return delta.x * delta.x + delta.y * delta.y < 2.25f;
                    }))
                    continue;
                position = candidate;
                found = true;
                break;
            }
            if (found)
                break;
        }
        if (!found)
            break;
        auto* station = new CSWSPlaceable(OBJECT_INVALID);
        if (!station->LoadFromTemplate(CResRef(templates[i]), 0)) {
            delete station;
            break;
        }
        station->m_bearing = heading + (i == 0 ? 1.5707963f : 0.f);
        station->AddToArea(area, position, 1);
        occupied.push_back(position);
    }
    if (occupied.size() == 3 || std::getenv("K1_SANDBOX_MENU_TEST"))
        fprintf(stderr, "K1_SANDBOX_STATIONS module=%s count=%zu\n",
                name.CStr(), occupied.size());
}

void K1SandboxProbeDune()
{
    static bool ran = false;
    auto* server = g_pAppManager->m_pServerExoApp;
    if (ran || !server || !K1IsSandboxModule(server->GetModuleName()))
        return;
    auto* module = server->GetModule();
    auto* player = server->GetPlayerCreature();
    if (!module || !player || !player->GetArea())
        return;
    const auto consoleId = module->FindObjectByTagOrdinal(CExoString(DuneConsoleTag), 0);
    auto* console = server->GetPlaceableByGameObjectID(consoleId);
    auto* chest = server->GetPlaceableByGameObjectID(module->FindObjectByTagOrdinal(CExoString(DuneChestTag), 0));
    ran = true;
    const auto& pos = player->m_position;
    auto* area = static_cast<CSWSArea*>(player->GetArea());
    int others = 0;
    for (int i = 0; i < area->m_aObjectsByX.m_count; ++i) {
        auto* creature = server->GetCreatureByGameObjectID(area->m_aObjectsByX.m_pArray[i]);
        if (creature && creature != player)
            ++others;
    }
    const auto distance = [&](CSWSPlaceable* object) {
        if (!object)
            return -1.0f;
        const Vector delta = object->m_position - pos;
        return std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    };
    fprintf(stderr, "K1_SANDBOX_DUNE_READY pos=%.3f,%.3f,%.3f npcs=%d console=%.2f chest=%.2f items=%d\n",
            pos.x, pos.y, pos.z, others, distance(console), distance(chest),
            chest ? DuneChestItems(*chest) : 0);
    fprintf(stderr, "K1_SANDBOX_DUNE_CLASSES count=%u jedi=%u jedi_level=%u can_level=%d bearing=%.3f\n",
            player->m_pStats->m_numClasses, player->m_pStats->GetClass(1),
            player->m_pStats->GetClassLevel(1, 0), player->m_pStats->CanLevelUp(),
            console ? console->m_bearing : 0.f);
    if (auto* clientPlayer = g_pAppManager->m_pClientExoApp->GetPlayerCreature()) {
        auto* stats = clientPlayer->m_pStats;
        const auto levelUpClass = stats->GetClassLeveledUpIn();
        const int powerChoices = levelUpClass < g_pRules->m_nNumClasses
            ? g_pRules->m_paClasses[levelUpClass].GetSpellGain(1, 0) : 0;
        fprintf(stderr, "K1_SANDBOX_DUNE_LEVEL_UP class=%u jedi=%d first_level_powers=%d\n",
                levelUpClass, CSWClass::IsJedi(levelUpClass), powerChoices);
    }
    if (!console || !chest)
        return;
    if (std::getenv("K1_CONTROLLER_LOOT_TEST")) {
        chest->OpenInventory(player->m_objectId,0);
        return;
    }
    if (std::getenv("K1_SANDBOX_DUNE_BENCH_PROBE")) {
        const auto bench = module->FindObjectByTagOrdinal(CExoString(DuneBenchTag), 0);
        const auto* station = server->GetPlaceableByGameObjectID(bench);
        int supplied = 0;
        for (const auto* name : {"g_a_class8005", "g_i_upgrade005"}) {
            auto* item = new CSWSItem(OBJECT_INVALID);
            if (item->LoadFromTemplate(CResRef(name)) &&
                player->AcquireItem(&item, OBJECT_INVALID, OBJECT_INVALID, 1))
                ++supplied;
            else
                delete item;
        }
        fprintf(stderr, "K1_SANDBOX_DUNE_BENCH_PROBE present=%d supplied=%d\n",
                station != nullptr, supplied);
        if (station)
            player->AddUseObjectAction(bench);
        return;
    }
    player->AddUseObjectAction(consoleId);
}
