#pragma once

#include <chrono>
#include "port/k1engage.h"

extern unsigned int pressedGamepadButtons;

// Button events handle the first step. Only the focused list repeats after a hold.
class K1SandboxPadScroll {
public:
    void Update(CSWGuiPanel& panel, CSWGuiListBox& first, CSWGuiListBox& second) {
        const auto& modals=panel.m_pGuiManager->m_modalPanels;
        auto* focus=panel.GetActiveControl();
        auto* list=focus==&first?&first:focus==&second?&second:nullptr;
        const bool up=(pressedGamepadButtons & K1PadUp)!=0;
        const bool down=(pressedGamepadButtons & K1PadDown)!=0;
        const int direction=int(down)-int(up);
        if(!list || !K1ControllerPointerActive() || !direction ||
           !modals.m_count || modals.m_pArray[modals.m_count-1]!=&panel) {
            m_list=nullptr;
            return;
        }
        const auto now=std::chrono::steady_clock::now();
        if(list!=m_list || direction!=m_direction) {
            m_list=list;
            m_direction=direction;
            m_next=now+std::chrono::milliseconds(330);
        } else if(now>=m_next) {
            m_next=now+std::chrono::milliseconds(85);
            const int before=list->m_nSelectedIndex;
            list->HandleInputEvent(direction>0?INPUTEVENT_GUI_DPAD_DOWN:INPUTEVENT_GUI_DPAD_UP,1);
            if(before!=list->m_nSelectedIndex && std::getenv("K1_CONTROLLER_TEST"))
                fprintf(stderr,"K1_CONTROLLER sandbox_scroll list=%d row=%d\n",list==&first?0:1,list->m_nSelectedIndex);
        }
    }

private:
    CSWGuiListBox* m_list=nullptr;
    int m_direction=0;
    std::chrono::steady_clock::time_point m_next;
};
