#pragma once

// The two that are not stocked. Neither is one of the sixteen fish, neither
// takes a place in the school, and neither is in the tank most of the time.
void visitorsInit();
void visitorsStep(float dt);
void visitorsDraw();

// True while something is in the water, so the console can say what.
const char* visitorName();

// For the console: 0 = away, 1 = coming in, 2 = working the water, 3 = leaving.
int visitorState();
float visitorWait();   // seconds until the next attempt, when away

// Console only: bring one in now instead of waiting. -1 sends the current one
// away, 0 picks at random, 1 is the seahorse, 2 the octopus.
void visitorsSummon(int which);
