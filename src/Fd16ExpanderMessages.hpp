#pragma once

// Double-buffered expander messages between Fd16 (main) and Fd16Expander.
// Each direction's buffers are owned by the receiving module: the main
// module allocates the ExpToMain pair in its rightExpander, and the
// expander allocates the MainToExp pair in its leftExpander. Writers fill
// the partner's producerMessage and request a flip; readers consume the
// consumerMessage (one sample of latency, per the Rack SDK pattern).

struct Fd16ExpToMainMsg {
	float mixL[16] = {};
	float mixR[16] = {};
	float sendL[16][4] = {};
	float sendR[16][4] = {};
	bool anySolo = false;
};

struct Fd16MainToExpMsg {
	bool anySolo = false;
	// Per-expander-channel group state forwarded from the main module
	// (channel groups live on the main; see FD16_Design.md). Defaults are
	// neutral so a standalone expander (no main ever flips) is unaffected.
	float groupGain[16] = {1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f};
	bool groupMuted[16] = {};
	bool groupSolo[16] = {};
};
