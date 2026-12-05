#pragma once

class CSWCameraOnAStick;
bool K1ModernExploring();
int K1ModernCursor();
bool K1ModernCamera(CSWCameraOnAStick* camera);
void K1ModernMouseDelta(int dx, int dy);
void K1ModernWalkKey(bool held);
bool K1ModernWalkHeld();
bool K1ToggleWalkActive();
void K1ModernLateralKey(int direction, bool held);
