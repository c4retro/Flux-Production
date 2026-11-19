#pragma once
struct FluxDxgiMethods {void* present;void* present1;void* resize;void* resize1;};
// Uses SDK C-interface field names, not guessed vtable index constants.
extern "C" bool FluxGetDxgiMethods(void* chain,void* chain1,void* chain3,FluxDxgiMethods* output);
