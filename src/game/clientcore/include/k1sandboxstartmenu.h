#pragma once
#include "k1sandboxsaves.h"
#include "clientexoappinternal.h"
#include <sstream>

void StartK1CharacterSession(const CExoString& module);

// The front-end keeps the selected destination while moving between the two pages.
class K1SandboxStartMenu final : public CSWGuiPanel {
public:
    explicit K1SandboxStartMenu(CSWGuiManager* manager)
        : CSWGuiPanel(manager), m_scale(g_SDL_mode.h / 768.0f)
    {
        StartLoadFromLayout(CResRef("optionsmain"), 1, 1, 1);
        InitControl(m_style, CExoString("BTN_GAMEPLAY"), 1, 1, 0, 0, 0);
        StopLoadFromLayout();
        ScaleExtentForResolution();
        m_style.m_tail.bVisible = 0;
        m_contentX = (m_extent.w - int(640 * m_scale)) / 2;
        m_contentY = (m_extent.h - int(600 * m_scale)) / 2;
        const CSWGuiBorderParams frame(CResRef("boxline1"), CResRef("boxline2"),
            CResRef("blackfill"), 2, 6, 1.f, Vector(1, 1, 1), 9);
        CSWGuiTextParams text;
        const auto& styleText = m_style.m_text.m_params;
        text.SetBaseFont(CResRef(styleText.m_szBaseFont));
        text.SetFont(styleText.m_resRefFont);
        text.SetDefaultColor(styleText.m_defaultColor);
        text.SetAlignment(SWGUIALIGN_CENTER | SWGUIALIGN_MIDDLE);
        const CSWGuiBorderParams plain(CResRef(), CResRef(), CResRef(),
            0, 0, 0, Vector(1, 1, 1), 0);
        const CSWGuiBorderParams portrait(CResRef(), CResRef(), CResRef(),
            2, 0, 1.f, Vector(1, 1, 1), 0);
        Label(m_title, "Map", Rect(180, 30, 280, 38), text, plain);
        Label(m_map, "Training", Rect(150, 75, 340, 42), text, plain);
        Label(m_moduleTitle, "Module", Rect(180, 124, 280, 38), text, plain);
        Label(m_module, "Combat Arena", Rect(120, 167, 400, 42), text, plain);
        Label(m_preview, "Combat Arena", Rect(115, 226, 410, 276), text, frame);
        LoadDestinations();

        Button(Back, "Back", Rect(18, 18, 110, 42), text);
        Button(MapLeft, "<", Rect(100, 75, 50, 42), text);
        Button(MapRight, ">", Rect(490, 75, 50, 42), text);
        Button(ModuleLeft, "<", Rect(65, 167, 50, 42), text);
        Button(ModuleRight, ">", Rect(525, 167, 50, 42), text);
        Button(Continue, "Continue", Rect(210, 522, 220, 48), text);
        Button(NewCharacter, "New Character", Rect(115, 112, 410, 48), text);
        for (int i = 0; i < CharactersPerPage; ++i) {
            const int y = 176 + i * 105;
            Button(static_cast<Action>(CharacterFirst + i), "", Rect(95, y, 450, 94), text);
            Label(m_portraits[i], "", Rect(106, y + 8, 77, 77), text, portrait);
            Label(m_names[i], "", Rect(191, y + 18, 337, 25), text, plain);
            Label(m_levels[i], "", Rect(191, y + 47, 337, 24), text, plain);
        }
        Button(PreviousCharacters, "<", Rect(220, 505, 55, 42), text);
        Label(m_pageNumber, "1 / 1", Rect(280, 505, 80, 42), text, plain);
        Button(NextCharacters, ">", Rect(365, 505, 55, 42), text);
        Link(MapLeft, 3, MapRight);
        Link(ModuleLeft, 3, ModuleRight);
        Link(MapLeft, 2, ModuleLeft);
        Link(MapRight, 2, ModuleRight);
        Link(ModuleLeft, 2, Continue);
        Refresh();
        SetActiveControl(&m_buttons[MapLeft], 0);
    }

    void HandleInputEvent(int type, int value) override
    {
        if (value && (type == INPUTEVENT_GUI_B || type == INPUTEVENT_GUI_BACK)) {
            GoBack();
            return;
        }
        CSWGuiPanel::HandleInputEvent(type, value);
    }

private:
    enum Action {
        Back, MapLeft, MapRight, ModuleLeft, ModuleRight, Continue,
        NewCharacter, CharacterFirst, CharacterSecond, CharacterThird,
        PreviousCharacters, NextCharacters, Count
    };
    static constexpr int CharactersPerPage = 3;
    CSWGuiButton m_buttons[Count];
    CSWGuiButton m_style;
    CSWGuiLabel m_title, m_map, m_moduleTitle, m_module, m_preview;
    CSWGuiLabel m_portraits[CharactersPerPage], m_names[CharactersPerPage];
    CSWGuiLabel m_levels[CharactersPerPage], m_pageNumber;
    std::vector<K1SandboxSaves::Character> m_characters;
    struct Destination { std::string label, module, preview; };
    struct Map { std::string name; std::vector<Destination> destinations; };
    std::vector<Map> m_maps;
    int m_page = 0;
    float m_scale;
    int m_contentX = 0;
    int m_contentY = 0;
    int m_mapIndex = 0;
    int m_moduleIndex = 0;
    bool m_characterPage = false;

    void Link(Action from, int direction, Action to)
    {
        m_buttons[from].SetMoveToControl(direction, &m_buttons[to]);
        m_buttons[to].SetMoveToControl((direction + 2) % 4, &m_buttons[from]);
    }

    CSWGuiExtent Rect(int x, int y, int width, int height) const
    {
        return CSWGuiExtent(m_contentX + int(x * m_scale), m_contentY + int(y * m_scale),
                            int(width * m_scale), int(height * m_scale));
    }

    void Label(CSWGuiLabel& control, const char* caption, const CSWGuiExtent& extent,
               CSWGuiTextParams& text, const CSWGuiBorderParams& border)
    {
        text.SetText(CExoString(caption));
        control.Initialize(extent, text, border, 1.f);
        control.m_tail.bIgnoreMouse = true;
        AddControl(&control);
    }

    void Button(Action action, const char* caption, const CSWGuiExtent& extent,
                CSWGuiTextParams& text)
    {
        text.SetText(CExoString(caption));
        auto& button = m_buttons[action];
        button.Initialize(extent, text, m_style.m_border.m_params, m_style.m_borderHilight.m_params);
        button.AddEvent(INPUTEVENT_GUI_A, this,
            static_cast<void (CSWGuiObject::*)(CSWGuiControl*)>(&K1SandboxStartMenu::OnClick));
        AddControl(&button);
    }

    void LoadDestinations()
    {
        if (std::getenv("K1_SANDBOX_DEVELOPER")) {
            CExoFile file("MODULES:sandbox", RESTYPE_TXT, CExoString("rb"));
            const auto size = file.FileOpened() ? file.GetSize() : 0;
            if (size > 0 && size < 65536) {
                std::string data(size, '\0');
                if (file.Read(&data[0], 1, size) == size) {
                    std::istringstream lines(data);
                    std::string line;
                    while (std::getline(lines, line)) {
                        std::istringstream fields(line);
                        std::string map;
                        Destination destination;
                        if (!std::getline(fields, map, '|') ||
                            !std::getline(fields, destination.label, '|') ||
                            !std::getline(fields, destination.module, '|') ||
                            !std::getline(fields, destination.preview) ||
                            !K1IsSandboxModule(CExoString(destination.module.c_str())))
                            continue;
                        if (destination.module == "k1sb_ebo_m46ab" || map == "Rakata Mind Prison")
                            continue;
                        auto entry = std::find_if(m_maps.begin(), m_maps.end(),
                            [&](const Map& item) { return item.name == map; });
                        if (entry == m_maps.end()) {
                            m_maps.push_back({map, {}});
                            entry = m_maps.end() - 1;
                        }
                        entry->destinations.push_back(destination);
                    }
                }
            }
        }
        if (m_maps.empty()) {
            m_maps = {
                {"Training", {{"Combat Arena", "", "blackfill"}}},
                {"Tatooine", {{"Anchorhead", "", "lbl_mapm17aa"},
                             {"Dune Sea", "k1sbdune", "lbl_mapm18aa"}}},
            };
        }
        const auto byName = [](const std::string& a, const std::string& b) {
            return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                [](unsigned char x, unsigned char y) { return std::tolower(x) < std::tolower(y); });
        };
        std::stable_sort(m_maps.begin(), m_maps.end(), [&](const Map& a, const Map& b) {
            return byName(a.name, b.name);
        });
        for (auto& map : m_maps)
            std::stable_sort(map.destinations.begin(), map.destinations.end(),
                [&](const Destination& a, const Destination& b) { return byName(a.label, b.label); });
    }

    const Destination& SelectedDestination() const
    {
        return m_maps[m_mapIndex].destinations[m_moduleIndex];
    }

    void Refresh()
    {
        const auto& map = m_maps[m_mapIndex];
        const auto& destination = SelectedDestination();
        m_title.m_text.m_params.SetText(CExoString(m_characterPage ? "Pick a Character" : "Map"));
        m_map.m_text.m_params.SetText(CExoString(map.name.c_str()));
        m_module.m_text.m_params.SetText(CExoString(destination.label.c_str()));
        m_preview.m_text.m_params.SetText(CExoString(""));
        m_preview.m_border.m_params.SetFillImage(CResRef(destination.preview.c_str()), 0);
        for (auto* control : {&m_map, &m_moduleTitle, &m_module, &m_preview})
            control->m_tail.bVisible = !m_characterPage;
        for (int action = MapLeft; action <= Continue; ++action)
            m_buttons[action].m_tail.bVisible = !m_characterPage;
        const bool multiple = map.destinations.size() > 1;
        m_buttons[ModuleLeft].SetEnabled(multiple);
        m_buttons[ModuleRight].SetEnabled(multiple);
        Link(MapLeft, 2, multiple ? ModuleLeft : Continue);
        m_buttons[MapRight].SetMoveToControl(2, &m_buttons[multiple ? ModuleRight : Continue]);
        if (multiple) {
            Link(ModuleLeft, 2, Continue);
            m_buttons[ModuleRight].SetMoveToControl(2, &m_buttons[Continue]);
        }
        m_buttons[NewCharacter].m_tail.bVisible = m_characterPage;
        RefreshCharacters();
        Link(Back, 2, m_characterPage ? NewCharacter : MapLeft);
        if (std::getenv("K1_SANDBOX_MENU_TEST"))
            fprintf(stderr, "K1_SANDBOX_MENU page=%s map=%d module=%d\n",
                    m_characterPage ? "character" : "destination", m_mapIndex, m_moduleIndex);
    }

    void RefreshCharacters()
    {
        const int count = static_cast<int>(m_characters.size());
        const int pages = (count + CharactersPerPage - 1) / CharactersPerPage;
        const bool showPaging = m_characterPage && pages > 1;
        m_pageNumber.m_tail.bVisible = showPaging;
        m_buttons[PreviousCharacters].m_tail.bVisible = showPaging;
        m_buttons[NextCharacters].m_tail.bVisible = showPaging;
        m_buttons[PreviousCharacters].SetEnabled(m_page > 0);
        m_buttons[NextCharacters].SetEnabled(m_page + 1 < pages);
        if (showPaging) {
            char page[48];
            snprintf(page, sizeof(page), "%d / %d", m_page + 1, pages);
            m_pageNumber.m_text.m_params.SetText(CExoString(page));
        }

        m_buttons[NewCharacter].SetMoveToControl(2, nullptr);
        Action preceding = NewCharacter;
        for (int i = 0; i < CharactersPerPage; ++i) {
            const int index = m_page * CharactersPerPage + i;
            const bool visible = m_characterPage && index < count;
            const auto action = static_cast<Action>(CharacterFirst + i);
            m_buttons[action].m_tail.bVisible = visible;
            for (auto* label : {&m_portraits[i], &m_names[i], &m_levels[i]})
                label->m_tail.bVisible = visible;
            if (!visible)
                continue;

            Link(preceding, 2, action);
            m_buttons[action].SetMoveToControl(2, nullptr);
            preceding = action;
            const auto& entry = m_characters[index];
            m_portraits[i].m_border.m_params.SetFillImage(entry.portrait, 0);
            m_portraits[i].m_border.m_params.m_flags.nFillStyle = 2;
            m_names[i].m_text.m_params.SetText(entry.name);
            char detail[32];
            snprintf(detail, sizeof(detail), "Level %d", entry.level);
            m_levels[i].m_text.m_params.SetText(CExoString(detail));
            if (std::getenv("K1_SANDBOX_MENU_TEST"))
                fprintf(stderr, "K1_SANDBOX_CARD source=%s level=%d portrait=%d\n",
                        entry.sandbox ? "sandbox" : "story", entry.level,
                        m_portraits[i].m_border.m_pFillImage != nullptr);
        }
        if (showPaging) {
            Link(PreviousCharacters, 3, NextCharacters);
            Link(preceding, 2, m_page > 0 ? PreviousCharacters : NextCharacters);
            m_buttons[PreviousCharacters].SetMoveToControl(0, &m_buttons[preceding]);
            m_buttons[NextCharacters].SetMoveToControl(0, &m_buttons[preceding]);
        }
    }

    void GoBack()
    {
        if (m_characterPage) {
            m_characterPage = false;
            Refresh();
            SetActiveControl(&m_buttons[Continue], 0);
            return;
        }
        SetToBeDeleted(1);
    }

    bool DestinationAvailable() const
    {
        const auto& selected = SelectedDestination().module;
        if (selected.empty() || (!std::getenv("K1_SANDBOX_DUNE_PROFILE") &&
                                !std::getenv("K1_SANDBOX_DEVELOPER")))
            return false;
        CExoFile file(CExoString("MODULES:") + selected.c_str(), RESTYPE_MOD, CExoString("rb"));
        return file.FileOpened();
    }

    void OnClick(CSWGuiControl* control)
    {
        if (!control->m_tail.nCurrentEventArg)
            return;
        if (control == &m_buttons[Back]) {
            GoBack();
            return;
        }
        for (int action = CharacterFirst; action <= CharacterThird; ++action) {
            if (control == &m_buttons[action]) {
                const int index = m_page * CharactersPerPage + action - CharacterFirst;
                if (index >= static_cast<int>(m_characters.size()))
                    return;
                if (!DestinationAvailable()) {
                    m_title.m_text.m_params.SetText(CExoString("This destination is unavailable"));
                    return;
                }
                auto entry = m_characters[index];
                auto* client = g_pAppManager->m_pClientExoApp;
                g_pAppManager->CreateServer(0);
                if (!K1SandboxSaves::ReadCharacter(entry.slot, entry, true)) {
                    m_title.m_text.m_params.SetText(CExoString("Could not load character"));
                    return;
                }
                client->BusyWaitMenuMusic();
                client->GetInGameGui()->SetGlobalUnpauseableState(1);
                K1SandboxSaves::UseSandboxSavePath(true);
                if (auto* menu = client->m_pInternal->m_pMainMenuPanel)
                    menu->SetToBeDeleted(1);
                SetToBeDeleted(1);
                if (std::getenv("K1_SANDBOX_MENU_TEST"))
                    fprintf(stderr, "K1_SANDBOX_IMPORT source=%s level=%d\n",
                            entry.sandbox ? "sandbox" : "story", entry.level);
                StartK1CharacterSession(CExoString(SelectedDestination().module.c_str()));
                return;
            }
        }
        if (control == &m_buttons[MapLeft] || control == &m_buttons[MapRight]) {
            const int count = static_cast<int>(m_maps.size());
            m_mapIndex = (m_mapIndex + count + (control == &m_buttons[MapRight] ? 1 : -1)) % count;
            m_moduleIndex = 0;
        } else if (control == &m_buttons[ModuleLeft] || control == &m_buttons[ModuleRight]) {
            const int count = static_cast<int>(m_maps[m_mapIndex].destinations.size());
            m_moduleIndex = (m_moduleIndex + count + (control == &m_buttons[ModuleRight] ? 1 : -1)) % count;
        } else if (control == &m_buttons[Continue]) {
            m_characterPage = true;
            m_characters = K1SandboxSaves::List();
            m_page = 0;
            if (std::getenv("K1_SANDBOX_MENU_TEST")) {
                fprintf(stderr, "K1_SANDBOX_ROSTER count=%zu\n", m_characters.size());
                for (const auto& entry : m_characters)
                    fprintf(stderr, "K1_SANDBOX_ROSTER source=%s level=%d portrait=%d\n",
                            entry.sandbox ? "sandbox" : "story", entry.level, entry.portrait.IsValid());
            }
            Refresh();
            SetActiveControl(&m_buttons[NewCharacter], 0);
            return;
        } else if (control == &m_buttons[PreviousCharacters] || control == &m_buttons[NextCharacters]) {
            m_page += control == &m_buttons[PreviousCharacters] ? -1 : 1;
            RefreshCharacters();
            SetActiveControl(&m_buttons[CharacterFirst], 0);
            return;
        } else if (control == &m_buttons[NewCharacter]) {
            auto* creator = new CSWGuiClassSelection(m_pGuiManager,
                CExoString(DestinationAvailable() ? SelectedDestination().module.c_str() : ""));
            // The native panel dismisses its loading screen in OnPanelAdded.
            m_pGuiManager->AddPanel(creator, 2, 1);
            m_pGuiManager->PushModalPanel(creator);
            // Adding it beneath the full-screen picker clears its draw flag.
            // Recompute visibility after placing the creator above the picker.
            m_pGuiManager->DetermineNeedToDraw();
            if (std::getenv("K1_SANDBOX_MENU_TEST"))
                fprintf(stderr, "K1_SANDBOX_MENU creator draw=%d\n",
                        (creator->m_stateFlags & PANEL_STATE_DRAW) != 0);
            return;
        }
        Refresh();
    }
};
