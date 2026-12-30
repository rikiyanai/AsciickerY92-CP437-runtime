// Lets native tests build server/solo_web.cpp: what would run in the page is a function of the test.
#pragma once
#define EM_JS(result, name, params, ...) result name params;
#define EMSCRIPTEN_KEEPALIVE
