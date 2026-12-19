#pragma once
// The existing H29 build stays legacy. The H212 candidate stage explicitly
// selects the extension profile. Never switch profiles at runtime.
#ifndef KOKO_EXPRESSION_PREVIEW
#define KOKO_EXPRESSION_PREVIEW 0
#endif
#if KOKO_EXPRESSION_PREVIEW
#define KOKO_FIRMWARE_LABEL "H212"
#else
#define KOKO_FIRMWARE_LABEL "H29"
#endif
