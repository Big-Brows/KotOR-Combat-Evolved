#include "k2stdint.h"
#include "nwrules.h"
#include "exostring.h"
#include "exolocstringinternal.h"

#include "port/libcstring.h"
#if KOTOR1 && defined(K2_UI_PC)
#include "port/k1engage.h"
#include <string>
#endif

CSWFeat::CSWFeat()
{
    m_nNameStrRef = -1;
    m_nDescriptionStrRef = -1;
    m_nMinAttackBonus = 0;
    m_nMinSTR = 0;
    m_nMinDEX = 0;
    m_nMinINT = 0;
    m_nMinWIS = 0;
    memset(&m_nPrereqFeat1, -1, 16);  // idiom-exempt: 16 == the eight sentinel shorts +0x34..+0x43
    m_nMinSpellLvl = 0;
    m_maxUses = 0;
    m_nSuccessor = -1;
    m_nSpellId = -1;
    m_nFlags = (m_nFlags & ~FLAG_MASK) | FLAG_PRESENT;
#if !KOTOR1
    memset(&m_nHandmaidenGrantLevel, 0, 7);  // idiom-exempt: 7 == the seven grant bytes +0x44..+0x4a
#endif
}

// Same lookup as CSWRules::GetMasterFeatNameText and GetMasterFeatDescriptionText, but keyed by
// the row's own strref rather than an array subscript.
CExoString CSWFeat::GetDescriptionText()
{
    STR_RES res;
    g_pTlkTable->Fetch(m_nDescriptionStrRef, res, CTlkTable::GENDER_MALE);
#if KOTOR1 && defined(K2_UI_PC)
    if(K1EngageEnabled()) {
        std::string text=res.text.CStr();
        const char* from=nullptr;
        const char* to=nullptr;
        if(m_nDescriptionStrRef>=1156 && m_nDescriptionStrRef<=1162) {
            from="+1 attack bonus";to="+1 damage bonus";
        } else if(m_nDescriptionStrRef>=41931 && m_nDescriptionStrRef<=41933) {
            from=" to attack and ";to=" to damage and ";
        } else if(m_nDescriptionStrRef==38655) {
            from="+2 to hit and damage";to="+4 damage";
        } else if(m_nDescriptionStrRef==38656) {
            from="+4 to hit and damage";to="+8 damage";
        }
        if(from) {
            const auto position=text.find(from);
            if(position!=std::string::npos)text.replace(position,strlen(from),to);
            return CExoString(text.c_str());
        }
    }
#endif
    return res.text;
}

CExoString CSWFeat::GetNameText()
{
    STR_RES res;
    g_pTlkTable->Fetch(m_nNameStrRef, res, CTlkTable::GENDER_MALE);
    return res.text;
}

CSWFeat::~CSWFeat()
{
}
