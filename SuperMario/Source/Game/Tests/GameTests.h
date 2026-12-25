#pragma once

#include <cstdio>

// Game-side self-tests (they may use legacy code). Return the number of failures.
int RunCollisionParityTests(FILE* Out, int Cases);
