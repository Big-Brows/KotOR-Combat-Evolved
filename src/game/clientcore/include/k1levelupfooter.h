#pragma once

#include <cstdio>
#include <cstdlib>

// Keep the native handlers for accepting, canceling, and spending recommended points.
inline bool K1LevelUpFooter(CSWGuiPanel& panel, CSWGuiButton& recommended, CSWGuiButton& cancel,
                          CSWGuiButton& accept, int& event, bool& confirm) {
    CSWGuiButton* buttons[]={&recommended,&cancel,&accept};
    int index=-1;
    for(int i=0;i<3;++i) if(panel.GetActiveControl()==buttons[i]) index=i;
    if(event==INPUTEVENT_GUI_LEFT_SHOULDER || event==INPUTEVENT_GUI_RIGHT_SHOULDER) {
        const int step=event==INPUTEVENT_GUI_RIGHT_SHOULDER?1:-1;
        if(index<0) index=step>0?2:0;
        for(int i=0;i<3;++i) {
            index=(index+step+3)%3;
            if(buttons[index]->m_tail.bVisible && buttons[index]->m_tail.bEnabled) {
                panel.SetActiveControl(buttons[index],1);
                if(std::getenv("K1_CONTROLLER_TEST"))
                    std::fprintf(stderr,"K1_CONTROLLER level_footer=%d\n",index);
                break;
            }
        }
        return true;
    }
    confirm=event==INPUTEVENT_GUI_A && index>=0;
    if(confirm) {
        const int actions[]={INPUTEVENT_GUI_Y,INPUTEVENT_GUI_B,INPUTEVENT_GUI_A};
        event=actions[index];
    }
    return false;
}
