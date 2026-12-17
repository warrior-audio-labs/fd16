#include "plugin.hpp"
#include "Fd16ExpanderMessages.hpp"
#include "MantraBridge.hpp"
#include <osdialog.h>
#include <cstdio>
#include <cstring>

struct Fd16 : Module {
	struct SelectedChannelQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int v = (int) std::round(getValue()) + 1;
			return string::f("Channel %d", clamp(v, 1, CHANNELS));
		}
	};

	struct GainDbParamQuantity : ParamQuantity {
		float getDisplayValue() override {
			return getValue();
		}
		void setDisplayValue(float displayValue) override {
			setValue(clamp(displayValue, getMinValue(), getMaxValue()));
		}
		std::string getUnit() override {
			return " dB";
		}
		std::string getDisplayValueString() override {
			float v = getValue();
			if (v <= getMinValue() + 0.01f)
				return "-inf";
			return string::f("%.1f", v);
		}
	};

	struct PanParamQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			float v = clamp(getValue(), -1.f, 1.f);
			int pct = (int) std::round(std::fabs(v) * 100.f);
			if (pct <= 0)
				return "Center";
			if (v < 0.f)
				return string::f("%d%% left", pct);
			return string::f("%d%% right", pct);
		}
	};
	static constexpr int CHANNELS = 16;
	static constexpr int RETURNS = 4;
	static constexpr int SENDS = 4;

	// Per-channel param layout (contiguous, repeated per channel)
	enum ChannelParam {
		CH_PAN = 0,
		CH_LEVEL,
		CH_MUTE,
		CH_SOLO,
		CH_SEND1,
		CH_SEND2,
		CH_SEND3,
		CH_SEND4,
		CH_PARAM_COUNT
	};

	// Per-return param layout
	enum ReturnParam {
		RET_LEVEL = 0,
		RET_MUTE,
		RET_PARAM_COUNT
	};

	static constexpr int CHANNEL_PARAMS_BASE = 0;
	static constexpr int RETURN_PARAMS_BASE = CHANNEL_PARAMS_BASE + CHANNELS * CH_PARAM_COUNT;
	static constexpr int MASTER_COMPRESSOR_PARAM = RETURN_PARAMS_BASE + RETURNS * RET_PARAM_COUNT;
	static constexpr int MASTER_WARMTH_PARAM = MASTER_COMPRESSOR_PARAM + 1;
	static constexpr int MASTER_LEVEL_PARAM = MASTER_WARMTH_PARAM + 1;
	static constexpr int MASTER_MUTE_PARAM = MASTER_LEVEL_PARAM + 1;
	static constexpr int MASTER_PROTECTION_PARAM = MASTER_MUTE_PARAM + 1;
	static constexpr int SELECTED_CHANNEL_PARAM = MASTER_PROTECTION_PARAM + 1;
	static constexpr int POLY_RECORD_MODE_PARAM = SELECTED_CHANNEL_PARAM + 1;
	// Channel groups (appended 2026-12-11): 4 groups x (Level, Mute, Solo).
	static constexpr int GROUP1_LEVEL_PARAM = POLY_RECORD_MODE_PARAM + 1;
	static constexpr int GROUP1_MUTE_PARAM = GROUP1_LEVEL_PARAM + 1;
	static constexpr int GROUP1_SOLO_PARAM = GROUP1_MUTE_PARAM + 1;
	static constexpr int GROUP2_LEVEL_PARAM = GROUP1_SOLO_PARAM + 1;
	static constexpr int GROUP2_MUTE_PARAM = GROUP2_LEVEL_PARAM + 1;
	static constexpr int GROUP2_SOLO_PARAM = GROUP2_MUTE_PARAM + 1;
	static constexpr int GROUP3_LEVEL_PARAM = GROUP2_SOLO_PARAM + 1;
	static constexpr int GROUP3_MUTE_PARAM = GROUP3_LEVEL_PARAM + 1;
	static constexpr int GROUP3_SOLO_PARAM = GROUP3_MUTE_PARAM + 1;
	static constexpr int GROUP4_LEVEL_PARAM = GROUP3_SOLO_PARAM + 1;
	static constexpr int GROUP4_MUTE_PARAM = GROUP4_LEVEL_PARAM + 1;
	static constexpr int GROUP4_SOLO_PARAM = GROUP4_MUTE_PARAM + 1;
	static constexpr int NUM_PARAMS = GROUP4_SOLO_PARAM + 1;
	static constexpr int GROUP_COUNT = 4;
	static constexpr int TOTAL_CHANNELS = CHANNELS + 16; // main 1-16 + expander 17-32

	static constexpr int channelParamId(int channel, int param) {
		return CHANNEL_PARAMS_BASE + channel * CH_PARAM_COUNT + param;
	}
	static constexpr int channelSendParamId(int channel, int send) {
		return channelParamId(channel, CH_SEND1 + send);
	}
	static constexpr int returnParamId(int ret, int param) {
		return RETURN_PARAMS_BASE + ret * RET_PARAM_COUNT + param;
	}

	// Per-channel inputs (contiguous per channel)
	enum ChannelInput {
		CH_IN_LEFT = 0,
		CH_IN_RIGHT,
		CH_INPUT_COUNT
	};
	enum ReturnInput {
		RET_IN_LEFT = 0,
		RET_IN_RIGHT,
		RET_INPUT_COUNT
	};
	static constexpr int CHANNEL_INPUTS_BASE = 0;
	static constexpr int RETURN_INPUTS_BASE = CHANNEL_INPUTS_BASE + CHANNELS * CH_INPUT_COUNT;
	static constexpr int NUM_INPUTS = RETURN_INPUTS_BASE + RETURNS * RET_INPUT_COUNT;

	static constexpr int channelInputId(int channel, int input) {
		return CHANNEL_INPUTS_BASE + channel * CH_INPUT_COUNT + input;
	}
	static constexpr int returnInputId(int ret, int input) {
		return RETURN_INPUTS_BASE + ret * RET_INPUT_COUNT + input;
	}

	// Outputs: send outputs grouped by return, then master, then per-channel direct outs
	enum ReturnOutput {
		RET_OUT_SEND_LEFT = 0,
		RET_OUT_SEND_RIGHT,
		RET_OUTPUT_COUNT
	};
	enum ChannelOutput {
		CH_OUT_LEFT = 0,
		CH_OUT_RIGHT,
		CH_OUTPUT_COUNT
	};
	static constexpr int SEND_OUTPUTS_BASE = 0;
	static constexpr int MASTER_LEFT_OUTPUT = SEND_OUTPUTS_BASE + RETURNS * RET_OUTPUT_COUNT;
	static constexpr int MASTER_RIGHT_OUTPUT = MASTER_LEFT_OUTPUT + 1;
	static constexpr int CHANNEL_DIRECT_OUTPUTS_BASE = MASTER_RIGHT_OUTPUT + 1;
	static constexpr int POLY_RECORD_OUTPUT = CHANNEL_DIRECT_OUTPUTS_BASE + CHANNELS * CH_OUTPUT_COUNT;
	static constexpr int NUM_OUTPUTS = POLY_RECORD_OUTPUT + 1;

	static constexpr int returnOutputId(int ret, int output) {
		return SEND_OUTPUTS_BASE + ret * RET_OUTPUT_COUNT + output;
	}
	static constexpr int channelDirectOutputId(int channel, int output) {
		return CHANNEL_DIRECT_OUTPUTS_BASE + channel * CH_OUTPUT_COUNT + output;
	}

	enum LightIds {
		NUM_LIGHTS
	};

	// Click-safe smoothing
	float channelGainSmooth[CHANNELS] = {};
	float returnGainSmooth[RETURNS] = {};
	float masterGainSmooth = 1.f;

	enum PolyRecordMode {
		POLY_REC_OFF = 0,
		POLY_REC_MASTER_STEREO,
		POLY_REC_STEMS_1_16,
		POLY_REC_RETURNS_ONLY,
		POLY_REC_MASTER_STEMS_RETURNS,
		POLY_REC_MODE_COUNT
	};
	int polyRecordMode = POLY_REC_STEMS_1_16;

	// Master compressor state (adapted from Airwindows ButterComp2 by Chris Johnson, MIT license)
	// Source reference: https://github.com/airwindows/airwindows (ButterComp2)
	double compControlAposL = 1.0, compControlAnegL = 1.0;
	double compControlBposL = 1.0, compControlBnegL = 1.0;
	double compControlAposR = 1.0, compControlAnegR = 1.0;
	double compControlBposR = 1.0, compControlBnegR = 1.0;
	double compTargetposL = 1.0, compTargetnegL = 1.0;
	double compTargetposR = 1.0, compTargetnegR = 1.0;
	double compLastOutputL = 0.0, compLastOutputR = 0.0;
	bool compFlip = false;

	struct ChannelSettings {
		float pan = 0.f;
		float level = 1.f;
		float mute = 0.f;
		float solo = 0.f;
		float sends[SENDS] = {0.f, 0.f, 0.f, 0.f};
	};

	std::string channelNames[CHANNELS];
	int groupAssign[TOTAL_CHANNELS] = {}; // 0 none, 1-4 = Group 1-4 (all 32 channels)
	bool renamePending = false;
	int renamePendingChannel = -1;
	std::string renamePendingText;
	rack::WeakPtr<ui::TextField> renameFieldPtr;

	mantra::MantraBridge bridge;
	bool bridgeCapsWritten = false;
	ChannelSettings channelClipboard;
	bool channelClipboardHasData = false;
	float sendClipboard[SENDS] = {0.f, 0.f, 0.f, 0.f};
	bool sendClipboardHasData = false;

	Fd16() {
		config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

		for (int c = 0; c < CHANNELS; c++) {
			int n = c + 1;
			configParam<PanParamQuantity>(channelParamId(c, CH_PAN), -1.f, 1.f, 0.f, string::f("Channel %d pan", n));
			configParam<GainDbParamQuantity>(channelParamId(c, CH_LEVEL), -90.f, 90.f, 0.f, string::f("Channel %d level", n));
			configSwitch(channelParamId(c, CH_MUTE), 0.f, 1.f, 0.f, string::f("Channel %d mute", n), {"Off", "On"});
			configSwitch(channelParamId(c, CH_SOLO), 0.f, 1.f, 0.f, string::f("Channel %d solo", n), {"Off", "On"});

			for (int s = 0; s < SENDS; s++) {
				configParam<GainDbParamQuantity>(channelSendParamId(c, s), -90.f, 90.f, -90.f, string::f("Channel %d send %d level", n, s + 1));
			}

			configInput(channelInputId(c, CH_IN_LEFT), string::f("Channel %d left/mono input", n));
			configInput(channelInputId(c, CH_IN_RIGHT), string::f("Channel %d right input", n));
			configOutput(channelDirectOutputId(c, CH_OUT_LEFT), string::f("Channel %d direct left output", n));
			configOutput(channelDirectOutputId(c, CH_OUT_RIGHT), string::f("Channel %d direct right output", n));

			channelGainSmooth[c] = 1.f;
		}

		for (int r = 0; r < RETURNS; r++) {
			int n = r + 1;
			configParam<GainDbParamQuantity>(returnParamId(r, RET_LEVEL), -90.f, 90.f, 0.f, string::f("Return %d level", n));
			configSwitch(returnParamId(r, RET_MUTE), 0.f, 1.f, 0.f, string::f("Return %d mute", n), {"Off", "On"});
			configInput(returnInputId(r, RET_IN_LEFT), string::f("Return %d left/mono input", n));
			configInput(returnInputId(r, RET_IN_RIGHT), string::f("Return %d right input", n));
			configOutput(returnOutputId(r, RET_OUT_SEND_LEFT), string::f("Send %d left/mono output", n));
			configOutput(returnOutputId(r, RET_OUT_SEND_RIGHT), string::f("Send %d right output", n));
			returnGainSmooth[r] = 1.f;
		}

		configParam(MASTER_COMPRESSOR_PARAM, 0.f, 1.f, 0.f, "Master compressor", "%", 0.f, 100.f);
		configParam(MASTER_WARMTH_PARAM, 0.f, 1.f, 0.f, "Master warmth drive", "%", 0.f, 100.f);
		configParam<GainDbParamQuantity>(MASTER_LEVEL_PARAM, -90.f, 90.f, 0.f, "Master level");
		configSwitch(MASTER_MUTE_PARAM, 0.f, 1.f, 0.f, "Master mute", {"Off", "On"});
		configSwitch(MASTER_PROTECTION_PARAM, 0.f, 1.f, 1.f, "Master output protection", {"Off", "On"});
		configParam<SelectedChannelQuantity>(SELECTED_CHANNEL_PARAM, 0.f, CHANNELS - 1, 0.f, "Selected channel for copy/paste");
		paramQuantities[SELECTED_CHANNEL_PARAM]->snapEnabled = true;
		configSwitch(POLY_RECORD_MODE_PARAM, 0.f, (float) (POLY_REC_MODE_COUNT - 1), (float) POLY_REC_STEMS_1_16, "Polyphonic recording mode", {"Off", "Stereo Master Mix only", "1-16 stems", "Returns only", "Master, stems, and returns"});
		paramQuantities[POLY_RECORD_MODE_PARAM]->snapEnabled = true;
		for (int g = 1; g <= GROUP_COUNT; g++) {
			configParam<GainDbParamQuantity>(groupLevelParamId(g), -90.f, 12.f, 0.f, string::f("Group %d level", g));
			configSwitch(groupMuteParamId(g), 0.f, 1.f, 0.f, string::f("Group %d mute", g), {"Off", "On"});
			configSwitch(groupSoloParamId(g), 0.f, 1.f, 0.f, string::f("Group %d solo", g), {"Off", "On"});
		}
		configOutput(MASTER_LEFT_OUTPUT, "Master left output");
		configOutput(MASTER_RIGHT_OUTPUT, "Master right output");
		configOutput(POLY_RECORD_OUTPUT, "Polyphonic recording out");
		refreshChannelPortNames();

		// Expander message buffers (expander writes producer, we read consumer).
		rightExpander.producerMessage = new Fd16ExpToMainMsg();
		rightExpander.consumerMessage = new Fd16ExpToMainMsg();

		initBridge();
	}

	void initBridge() {
		bridge.init(this, "FD16", "Fd16", "FD16");
		bridge.renameKinds = {"channel"};
		// Invoke actions: none exposed until confirmed undo-safe real actions are selected.
		bridge.invokeActions = {};
		bridge.onRename = [this](const std::string& kind, int index, const std::string& name, int /*contextIndex*/) -> std::string {
			if (kind != "channel")
				throw std::runtime_error("Unknown rename target.");
			int c = index - 1;
			if (c < 0 || c >= CHANNELS)
				throw std::runtime_error("Channel out of range.");
			std::string n = sanitizeChannelName(name);
			if (n == channelNames[c])
				return n.empty() ? string::f("Channel %d name already cleared.", index) : string::f("Channel %d is already called %s.", index, n.c_str());
			commitChannelRename(c, n);
			bridge.setTarget("channel", index, channelNames[c]);
			return n.empty() ? string::f("Cleared channel %d name.", index) : string::f("Renamed channel %d to %s.", index, n.c_str());
		};
		bridge.onInvoke = [](const std::string& /*action*/) -> std::string {
			throw std::runtime_error("No actions are available for this module.");
		};
		syncBridgeNames();
	}

	void syncBridgeNames() {
		for (int c = 0; c < CHANNELS; c++)
			bridge.setTarget("channel", c + 1, channelNames[c]);
		bridge.writeNames();
	}

	void onReset(const Module::ResetEvent& e) override {
		Module::onReset(e);
		for (int c = 0; c < CHANNELS; c++)
			channelNames[c].clear();
		refreshChannelPortNames();
		syncBridgeNames();
	}

	void onReset() override {
		Module::onReset();
		for (int c = 0; c < TOTAL_CHANNELS; c++)
			groupAssign[c] = 0;
	}

	~Fd16() {
		bridge.removeNames();
		bridge.removeCaps();
		delete (Fd16ExpToMainMsg*) rightExpander.producerMessage;
		delete (Fd16ExpToMainMsg*) rightExpander.consumerMessage;
	}

	static inline void readStereoInput(Input& leftIn, Input& rightIn, float& left, float& right) {
		bool l = leftIn.isConnected();
		bool r = rightIn.isConnected();
		if (l && r) {
			left = sanitize(leftIn.getVoltage());
			right = sanitize(rightIn.getVoltage());
		}
		else if (l) {
			left = right = sanitize(leftIn.getVoltage());
		}
		else if (r) {
			left = right = sanitize(rightIn.getVoltage());
		}
		else {
			left = right = 0.f;
		}
	}

	static inline void applyPan(float inL, float inR, float pan, float& outL, float& outR) {
		// Constant-power pan: pan -1..+1
		float p = clamp(pan, -1.f, 1.f);
		float angle = (p + 1.f) * (float(M_PI) * 0.25f); // 0..pi/2
		float leftGain = std::cos(angle);
		float rightGain = std::sin(angle);
		outL = inL * leftGain;
		outR = inR * rightGain;
	}

	inline void processMasterCompressor(float& left, float& right, float amount, float sampleRate) {
		if (amount <= 0.0001f)
			return;
		double sr = (sampleRate > 0.f) ? sampleRate : 44100.f;
		double overallscale = 1.0;
		overallscale /= 44100.0;
		overallscale *= sr;

		// Adapted from Airwindows ButterComp2 (Chris Johnson, MIT license).
		// One-knob mapping: amount drives compression; default 0 = off.
		double A = (double) clamp(amount, 0.f, 1.f);
		double inputgain = pow(10.0, (A * 14.0) / 20.0);
		double compfactor = 0.012 * (A / 135.0);
		double outputgain = inputgain;
		outputgain -= 1.0;
		outputgain /= 1.5;
		outputgain += 1.0;

		double inputSampleL = left;
		double inputSampleR = right;

		inputSampleL *= inputgain;
		inputSampleR *= inputgain;

		double divisor = compfactor / (1.0 + fabs(compLastOutputL));
		divisor /= overallscale;
		double remainder = divisor;
		divisor = 1.0 - divisor;

		double inputposL = inputSampleL + 1.0;
		if (inputposL < 0.0) inputposL = 0.0;
		double outputposL = inputposL / 2.0;
		if (outputposL > 1.0) outputposL = 1.0;
		inputposL *= inputposL;
		compTargetposL *= divisor;
		compTargetposL += (inputposL * remainder);
		double calcposL = pow((1.0 / compTargetposL), 2.0);

		double inputnegL = (-inputSampleL) + 1.0;
		if (inputnegL < 0.0) inputnegL = 0.0;
		double outputnegL = inputnegL / 2.0;
		if (outputnegL > 1.0) outputnegL = 1.0;
		inputnegL *= inputnegL;
		compTargetnegL *= divisor;
		compTargetnegL += (inputnegL * remainder);
		double calcnegL = pow((1.0 / compTargetnegL), 2.0);

		if (inputSampleL > 0) {
			if (compFlip) {
				compControlAposL *= divisor;
				compControlAposL += (calcposL * remainder);
			}
			else {
				compControlBposL *= divisor;
				compControlBposL += (calcposL * remainder);
			}
		}
		else {
			if (compFlip) {
				compControlAnegL *= divisor;
				compControlAnegL += (calcnegL * remainder);
			}
			else {
				compControlBnegL *= divisor;
				compControlBnegL += (calcnegL * remainder);
			}
		}

		divisor = compfactor / (1.0 + fabs(compLastOutputR));
		divisor /= overallscale;
		remainder = divisor;
		divisor = 1.0 - divisor;

		double inputposR = inputSampleR + 1.0;
		if (inputposR < 0.0) inputposR = 0.0;
		double outputposR = inputposR / 2.0;
		if (outputposR > 1.0) outputposR = 1.0;
		inputposR *= inputposR;
		compTargetposR *= divisor;
		compTargetposR += (inputposR * remainder);
		double calcposR = pow((1.0 / compTargetposR), 2.0);

		double inputnegR = (-inputSampleR) + 1.0;
		if (inputnegR < 0.0) inputnegR = 0.0;
		double outputnegR = inputnegR / 2.0;
		if (outputnegR > 1.0) outputnegR = 1.0;
		inputnegR *= inputnegR;
		compTargetnegR *= divisor;
		compTargetnegR += (inputnegR * remainder);
		double calcnegR = pow((1.0 / compTargetnegR), 2.0);

		if (inputSampleR > 0) {
			if (compFlip) {
				compControlAposR *= divisor;
				compControlAposR += (calcposR * remainder);
			}
			else {
				compControlBposR *= divisor;
				compControlBposR += (calcposR * remainder);
			}
		}
		else {
			if (compFlip) {
				compControlAnegR *= divisor;
				compControlAnegR += (calcnegR * remainder);
			}
			else {
				compControlBnegR *= divisor;
				compControlBnegR += (calcnegR * remainder);
			}
		}

		double totalmultiplierL;
		double totalmultiplierR;
		if (compFlip) {
			totalmultiplierL = (compControlAposL * outputposL) + (compControlAnegL * outputnegL);
			totalmultiplierR = (compControlAposR * outputposR) + (compControlAnegR * outputnegR);
		}
		else {
			totalmultiplierL = (compControlBposL * outputposL) + (compControlBnegL * outputnegL);
			totalmultiplierR = (compControlBposR * outputposR) + (compControlBnegR * outputnegR);
		}

		inputSampleL *= totalmultiplierL;
		inputSampleL /= outputgain;
		inputSampleR *= totalmultiplierR;
		inputSampleR /= outputgain;

		if (!std::isfinite(inputSampleL) || !std::isfinite(inputSampleR)
			|| !std::isfinite(totalmultiplierL) || !std::isfinite(totalmultiplierR)
			|| !std::isfinite(compTargetposL) || !std::isfinite(compTargetnegL)
			|| !std::isfinite(compTargetposR) || !std::isfinite(compTargetnegR)) {
			compControlAposL = compControlAnegL = compControlBposL = compControlBnegL = 1.0;
			compControlAposR = compControlAnegR = compControlBposR = compControlBnegR = 1.0;
			compTargetposL = compTargetnegL = compTargetposR = compTargetnegR = 1.0;
			compLastOutputL = compLastOutputR = 0.0;
			compFlip = false;
			left = 0.f;
			right = 0.f;
			return;
		}

		compLastOutputL = inputSampleL;
		compLastOutputR = inputSampleR;
		compFlip = !compFlip;

		left = (float) inputSampleL;
		right = (float) inputSampleR;
	}

	int getSelectedChannel() {
		return clamp((int) std::round(params[SELECTED_CHANNEL_PARAM].getValue()), 0, CHANNELS - 1);
	}

	static int groupLevelParamId(int g) { return GROUP1_LEVEL_PARAM + (g - 1) * 3; }
	static int groupMuteParamId(int g) { return GROUP1_LEVEL_PARAM + (g - 1) * 3 + 1; }
	static int groupSoloParamId(int g) { return GROUP1_LEVEL_PARAM + (g - 1) * 3 + 2; }
	float groupLevelGain(int g) {
		if (g < 1 || g > GROUP_COUNT)
			return 1.f;
		float db = sanitize(params[groupLevelParamId(g)].getValue());
		return (db <= -90.f) ? 0.f : std::pow(10.f, db / 20.f);
	}
	bool groupIsMuted(int g) {
		return g >= 1 && g <= GROUP_COUNT && params[groupMuteParamId(g)].getValue() > 0.5f;
	}
	bool groupIsSolo(int g) {
		return g >= 1 && g <= GROUP_COUNT && params[groupSoloParamId(g)].getValue() > 0.5f;
	}
	int groupMemberCount(int g) {
		int n = 0;
		for (int c = 0; c < TOTAL_CHANNELS; c++)
			if (groupAssign[c] == g)
				n++;
		return n;
	}
	bool anyGroupSoloActive() {
		for (int g = 1; g <= GROUP_COUNT; g++)
			if (groupIsSolo(g) && groupMemberCount(g) > 0)
				return true;
		return false;
	}

	static std::string sanitizeChannelName(const std::string& raw) {
		std::string cleaned;
		for (char ch : raw) {
			unsigned char uc = (unsigned char)ch;
			if (uc < 32 || uc == 127)
				continue;
			cleaned.push_back(ch);
		}
		size_t a = 0;
		while (a < cleaned.size() && std::isspace((unsigned char)cleaned[a])) a++;
		size_t b = cleaned.size();
		while (b > a && std::isspace((unsigned char)cleaned[b - 1])) b--;
		cleaned = cleaned.substr(a, b - a);
		if (cleaned.size() > 48) {
			cleaned.resize(48);
			while (!cleaned.empty() && std::isspace((unsigned char)cleaned.back()))
				cleaned.pop_back();
		}
		return cleaned;
	}
	std::string defaultChannelInputName(int c, int kind) {
		int n = c + 1;
		return (kind == CH_IN_LEFT)
			? string::f("Channel %d left/mono input", n)
			: string::f("Channel %d right input", n);
	}
	std::string defaultChannelOutputName(int c, int kind) {
		int n = c + 1;
		return (kind == CH_OUT_LEFT)
			? string::f("Channel %d direct left output", n)
			: string::f("Channel %d direct right output", n);
	}
	void refreshChannelPortNames() {
		for (int c = 0; c < CHANNELS; c++) {
			std::string suffix = channelNames[c].empty() ? "" : (": " + channelNames[c]);
			if (auto* info = getInputInfo(channelInputId(c, CH_IN_LEFT)))
				info->name = defaultChannelInputName(c, CH_IN_LEFT) + suffix;
			if (auto* info = getInputInfo(channelInputId(c, CH_IN_RIGHT)))
				info->name = defaultChannelInputName(c, CH_IN_RIGHT) + suffix;
			if (auto* info = getOutputInfo(channelDirectOutputId(c, CH_OUT_LEFT)))
				info->name = defaultChannelOutputName(c, CH_OUT_LEFT) + suffix;
			if (auto* info = getOutputInfo(channelDirectOutputId(c, CH_OUT_RIGHT)))
				info->name = defaultChannelOutputName(c, CH_OUT_RIGHT) + suffix;
		}
	}
	void commitChannelRename(int c, const std::string& raw) {
		if (c < 0 || c >= CHANNELS)
			return;
		std::string n = sanitizeChannelName(raw);
		if (n == channelNames[c])
			return;
		json_t* oldJ = toJson();
		channelNames[c] = n;
		refreshChannelPortNames();
		bridge.setTarget("channel", c + 1, channelNames[c]);
		bridge.writeNames();
		history::ModuleChange* h = new history::ModuleChange;
		h->name = "rename channel";
		h->moduleId = id;
		h->oldModuleJ = oldJ;
		h->newModuleJ = toJson();
		APP->history->push(h);
	}

	ChannelSettings getChannelSettings(int c) {
		ChannelSettings s;
		if (c < 0 || c >= CHANNELS)
			return s;
		s.pan = params[channelParamId(c, CH_PAN)].getValue();
		s.level = params[channelParamId(c, CH_LEVEL)].getValue();
		s.mute = params[channelParamId(c, CH_MUTE)].getValue();
		s.solo = params[channelParamId(c, CH_SOLO)].getValue();
		for (int i = 0; i < SENDS; i++)
			s.sends[i] = params[channelSendParamId(c, i)].getValue();
		return s;
	}

	static float gainToDb(float gain) {
		if (gain <= 0.0000316227766f) return -90.f;
		return clamp(20.f * std::log10(gain), -90.f, 90.f);
	}

	void setChannelSettings(int c, const ChannelSettings& s, bool valuesAreGain = false) {
		if (c < 0 || c >= CHANNELS)
			return;
		params[channelParamId(c, CH_PAN)].setValue(clamp(s.pan, -1.f, 1.f));
		float levelDb = valuesAreGain ? gainToDb(s.level) : clamp(s.level, -90.f, 90.f);
		params[channelParamId(c, CH_LEVEL)].setValue(levelDb);
		params[channelParamId(c, CH_MUTE)].setValue(clamp(s.mute, 0.f, 1.f));
		params[channelParamId(c, CH_SOLO)].setValue(clamp(s.solo, 0.f, 1.f));
		for (int i = 0; i < SENDS; i++) {
			float sendDb = valuesAreGain ? gainToDb(s.sends[i]) : clamp(s.sends[i], -90.f, 90.f);
			params[channelSendParamId(c, i)].setValue(sendDb);
		}
	}

	void copySelectedChannelSettings() {
		channelClipboard = getChannelSettings(getSelectedChannel());
		channelClipboardHasData = true;
	}

	void pasteSelectedChannelSettings() {
		if (!channelClipboardHasData)
			return;
		setChannelSettings(getSelectedChannel(), channelClipboard);
	}

	void copySelectedChannelSends() {
		int c = getSelectedChannel();
		for (int i = 0; i < SENDS; i++)
			sendClipboard[i] = params[channelSendParamId(c, i)].getValue();
		sendClipboardHasData = true;
	}

	void pasteSelectedChannelSends() {
		if (!sendClipboardHasData)
			return;
		int c = getSelectedChannel();
		for (int i = 0; i < SENDS; i++)
			params[channelSendParamId(c, i)].setValue(clamp(sendClipboard[i], -90.f, 90.f));
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "formatVersion", json_integer(2));

		json_t* channelsJ = json_array();
		for (int c = 0; c < CHANNELS; c++) {
			json_t* chJ = json_object();
			json_object_set_new(chJ, "pan", json_real(params[channelParamId(c, CH_PAN)].getValue()));
			json_object_set_new(chJ, "level", json_real(params[channelParamId(c, CH_LEVEL)].getValue()));
			json_object_set_new(chJ, "mute", json_boolean(params[channelParamId(c, CH_MUTE)].getValue() > 0.5f));
			json_object_set_new(chJ, "solo", json_boolean(params[channelParamId(c, CH_SOLO)].getValue() > 0.5f));
			json_t* sendsJ = json_array();
			for (int i = 0; i < SENDS; i++)
				json_array_append_new(sendsJ, json_real(params[channelSendParamId(c, i)].getValue()));
			json_object_set_new(chJ, "sends", sendsJ);
			if (!channelNames[c].empty())
				json_object_set_new(chJ, "name", json_string(channelNames[c].c_str()));
			json_array_append_new(channelsJ, chJ);
		}
		json_object_set_new(rootJ, "channels", channelsJ);

		json_t* returnsJ = json_array();
		for (int r = 0; r < RETURNS; r++) {
			json_t* rJ = json_object();
			json_object_set_new(rJ, "level", json_real(params[returnParamId(r, RET_LEVEL)].getValue()));
			json_object_set_new(rJ, "mute", json_boolean(params[returnParamId(r, RET_MUTE)].getValue() > 0.5f));
			json_array_append_new(returnsJ, rJ);
		}
		json_object_set_new(rootJ, "returns", returnsJ);

		json_t* masterJ = json_object();
		json_object_set_new(masterJ, "compressor", json_real(params[MASTER_COMPRESSOR_PARAM].getValue()));
		json_object_set_new(masterJ, "warmth", json_real(params[MASTER_WARMTH_PARAM].getValue()));
		json_object_set_new(masterJ, "level", json_real(params[MASTER_LEVEL_PARAM].getValue()));
		json_object_set_new(masterJ, "mute", json_boolean(params[MASTER_MUTE_PARAM].getValue() > 0.5f));
		json_object_set_new(masterJ, "protection", json_boolean(params[MASTER_PROTECTION_PARAM].getValue() > 0.5f));
		json_object_set_new(rootJ, "master", masterJ);

		json_t* groupsJ = json_array();
		for (int c = 0; c < TOTAL_CHANNELS; c++)
			json_array_append_new(groupsJ, json_integer(groupAssign[c]));
		json_object_set_new(rootJ, "channelGroups", groupsJ);
		json_object_set_new(rootJ, "polyRecordMode", json_integer(polyRecordMode));
		json_object_set_new(rootJ, "selectedChannel", json_integer(getSelectedChannel()));
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ)
			return;

		int formatVersion = 1;
		json_t* fvJ = json_object_get(rootJ, "formatVersion");
		if (fvJ && json_is_integer(fvJ))
			formatVersion = (int) json_integer_value(fvJ);
		bool valuesAreGain = (formatVersion < 2);
		auto toDb = [&](float v) -> float {
			return valuesAreGain ? gainToDb(v) : clamp(v, -90.f, 90.f);
		};

		json_t* channelsJ = json_object_get(rootJ, "channels");
		if (channelsJ && json_is_array(channelsJ)) {
			size_t n = std::min((size_t) CHANNELS, json_array_size(channelsJ));
			for (size_t c = 0; c < n; c++) {
				json_t* chJ = json_array_get(channelsJ, c);
				if (!chJ || !json_is_object(chJ))
					continue;
				json_t* panJ = json_object_get(chJ, "pan");
				json_t* levelJ = json_object_get(chJ, "level");
				json_t* muteJ = json_object_get(chJ, "mute");
				json_t* soloJ = json_object_get(chJ, "solo");
				if (panJ) params[channelParamId((int)c, CH_PAN)].setValue(clamp((float) json_number_value(panJ), -1.f, 1.f));
				if (levelJ) params[channelParamId((int)c, CH_LEVEL)].setValue(toDb((float) json_number_value(levelJ)));
				if (muteJ) params[channelParamId((int)c, CH_MUTE)].setValue(json_is_true(muteJ) ? 1.f : 0.f);
				if (soloJ) params[channelParamId((int)c, CH_SOLO)].setValue(json_is_true(soloJ) ? 1.f : 0.f);
				json_t* sendsJ = json_object_get(chJ, "sends");
				if (sendsJ && json_is_array(sendsJ)) {
					size_t sn = std::min((size_t) SENDS, json_array_size(sendsJ));
					for (size_t i = 0; i < sn; i++) {
						json_t* v = json_array_get(sendsJ, i);
						if (v)
							params[channelSendParamId((int)c, (int)i)].setValue(toDb((float) json_number_value(v)));
					}
				}
				json_t* nameJ = json_object_get(chJ, "name");
				if (nameJ && json_is_string(nameJ))
					channelNames[c] = sanitizeChannelName(json_string_value(nameJ));
			}
		}

		json_t* groupsJ = json_object_get(rootJ, "channelGroups");
		if (groupsJ && json_is_array(groupsJ)) {
			size_t gn = std::min((size_t)TOTAL_CHANNELS, json_array_size(groupsJ));
			for (size_t c = 0; c < gn; c++) {
				json_t* v = json_array_get(groupsJ, c);
				if (v && json_is_integer(v))
					groupAssign[c] = clamp((int)json_integer_value(v), 0, GROUP_COUNT);
			}
		}

		json_t* returnsJ = json_object_get(rootJ, "returns");
		if (returnsJ && json_is_array(returnsJ)) {
			size_t n = std::min((size_t) RETURNS, json_array_size(returnsJ));
			for (size_t r = 0; r < n; r++) {
				json_t* rJ = json_array_get(returnsJ, r);
				if (!rJ || !json_is_object(rJ))
					continue;
				json_t* levelJ = json_object_get(rJ, "level");
				json_t* muteJ = json_object_get(rJ, "mute");
				if (levelJ) params[returnParamId((int)r, RET_LEVEL)].setValue(toDb((float) json_number_value(levelJ)));
				if (muteJ) params[returnParamId((int)r, RET_MUTE)].setValue(json_is_true(muteJ) ? 1.f : 0.f);
			}
		}

		json_t* masterJ = json_object_get(rootJ, "master");
		if (masterJ && json_is_object(masterJ)) {
			json_t* compJ = json_object_get(masterJ, "compressor");
			json_t* warmthJ = json_object_get(masterJ, "warmth");
			json_t* levelJ = json_object_get(masterJ, "level");
			json_t* muteJ = json_object_get(masterJ, "mute");
			json_t* protJ = json_object_get(masterJ, "protection");
			if (compJ) params[MASTER_COMPRESSOR_PARAM].setValue(clamp((float) json_number_value(compJ), 0.f, 1.f));
			if (warmthJ) params[MASTER_WARMTH_PARAM].setValue(clamp((float) json_number_value(warmthJ), 0.f, 1.f));
			if (levelJ) params[MASTER_LEVEL_PARAM].setValue(toDb((float) json_number_value(levelJ)));
			if (muteJ) params[MASTER_MUTE_PARAM].setValue(json_is_true(muteJ) ? 1.f : 0.f);
			if (protJ) params[MASTER_PROTECTION_PARAM].setValue(json_is_true(protJ) ? 1.f : 0.f);
		}

		json_t* polyJ = json_object_get(rootJ, "polyRecordMode");
		if (polyJ && json_is_integer(polyJ)) {
			polyRecordMode = clamp((int) json_integer_value(polyJ), 0, POLY_REC_MODE_COUNT - 1);
			// Keep the panel param in sync so older patches/configs
			// without the param restore their saved mode.
			params[POLY_RECORD_MODE_PARAM].setValue((float) polyRecordMode);
		}

		json_t* selectedJ = json_object_get(rootJ, "selectedChannel");
		if (selectedJ)
			params[SELECTED_CHANNEL_PARAM].setValue((float) clamp((int) json_integer_value(selectedJ), 0, CHANNELS - 1));
		refreshChannelPortNames();
		syncBridgeNames();
	}

	void exportConfigDialog() {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "plugin", json_string("fd16"));
		json_object_set_new(rootJ, "module", json_string("fd16"));
		json_object_set_new(rootJ, "formatVersion", json_integer(2));
		json_t* dataJ = dataToJson();
		json_object_set_new(rootJ, "data", dataJ);

		char* path = osdialog_file(OSDIALOG_SAVE, NULL, "fd16-mixer-config.json", NULL);
		if (!path) {
			json_decref(rootJ);
			return;
		}
		FILE* f = std::fopen(path, "w");
		if (f) {
			char* s = json_dumps(rootJ, JSON_INDENT(2));
			if (s) {
				std::fputs(s, f);
				free(s);
			}
			std::fclose(f);
		}
		free(path);
		json_decref(rootJ);
	}

	bool importConfigDialog() {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path)
			return false;
		json_error_t error;
		json_t* rootJ = json_load_file(path, 0, &error);
		free(path);
		if (!rootJ)
			return false;

		json_t* pluginJ = json_object_get(rootJ, "plugin");
		json_t* moduleJ = json_object_get(rootJ, "module");
		if (!(pluginJ && json_is_string(pluginJ) && std::strcmp(json_string_value(pluginJ), "fd16") == 0 &&
			moduleJ && json_is_string(moduleJ) && std::strcmp(json_string_value(moduleJ), "fd16") == 0)) {
			json_decref(rootJ);
			return false;
		}

		json_t* dataJ = json_object_get(rootJ, "data");
		if (dataJ && json_is_object(dataJ))
			dataFromJson(dataJ);
		else
			dataFromJson(rootJ); // allow raw module state too

		json_decref(rootJ);
		return true;
	}

	void resetCompressorState() {
		compControlAposL = compControlAnegL = compControlBposL = compControlBnegL = 1.0;
		compControlAposR = compControlAnegR = compControlBposR = compControlBnegR = 1.0;
		compTargetposL = compTargetnegL = compTargetposR = compTargetnegR = 1.0;
		compLastOutputL = compLastOutputR = 0.0;
		compFlip = false;
	}

	void resetMixerConfig() {
		for (int c = 0; c < CHANNELS; c++) {
			params[channelParamId(c, CH_PAN)].setValue(0.f);
			params[channelParamId(c, CH_LEVEL)].setValue(0.f);
			params[channelParamId(c, CH_MUTE)].setValue(0.f);
			params[channelParamId(c, CH_SOLO)].setValue(0.f);
			for (int s = 0; s < SENDS; s++)
				params[channelSendParamId(c, s)].setValue(-90.f);
		}
		for (int r = 0; r < RETURNS; r++) {
			params[returnParamId(r, RET_LEVEL)].setValue(0.f);
			params[returnParamId(r, RET_MUTE)].setValue(0.f);
		}
		params[MASTER_COMPRESSOR_PARAM].setValue(0.f);
		params[MASTER_WARMTH_PARAM].setValue(0.f);
		params[MASTER_LEVEL_PARAM].setValue(0.f);
		params[MASTER_MUTE_PARAM].setValue(0.f);
		params[MASTER_PROTECTION_PARAM].setValue(1.f);
		params[SELECTED_CHANNEL_PARAM].setValue(0.f);
		params[POLY_RECORD_MODE_PARAM].setValue((float) POLY_REC_STEMS_1_16);
		polyRecordMode = POLY_REC_STEMS_1_16;
		for (int g = 1; g <= GROUP_COUNT; g++) {
			params[groupLevelParamId(g)].setValue(0.f);
			params[groupMuteParamId(g)].setValue(0.f);
			params[groupSoloParamId(g)].setValue(0.f);
		}
		for (int c = 0; c < TOTAL_CHANNELS; c++)
			groupAssign[c] = 0;
		for (int c = 0; c < CHANNELS; c++) channelGainSmooth[c] = 1.f;
		for (int r = 0; r < RETURNS; r++) returnGainSmooth[r] = 1.f;
		masterGainSmooth = 1.f;
		resetCompressorState();
	}

	static inline float sanitize(float x) {
		return std::isfinite(x) ? x : 0.f;
	}

	static inline float applyWarmth(float x, float drive) {
		if (drive <= 0.0001f)
			return x;
		float d = clamp(drive, 0.f, 1.f);
		float gain = 1.f + d * 4.f;
		float y = std::tanh(x * gain);
		// Simple makeup so warmth adds character without big level loss.
		float makeup = 1.f / std::tanh(gain * 0.5f);
		return y * makeup * 0.5f;
	}

	void process(const ProcessArgs& args) override {
		// Polyphonic recording mode is a panel param (synced from the
		// context menu and from saved JSON into the same param).
		polyRecordMode = clamp((int) std::round(sanitize(params[POLY_RECORD_MODE_PARAM].getValue())), 0, POLY_REC_MODE_COUNT - 1);

		// Solo-in-place: if any channel solo is active, only soloed channels pass.
		bool anySolo = false;
		for (int c = 0; c < CHANNELS; c++) {
			if (params[channelParamId(c, CH_SOLO)].getValue() > 0.5f) {
				anySolo = true;
				break;
			}
		}
		bool ownAnySolo = anySolo;
		bool groupAnySolo = anyGroupSoloActive();
		if (groupAnySolo)
			anySolo = true;

		// Linked expander (channels 17-32), if present on the right.
		Module* expModule = rightExpander.module;
		bool expanderLinked = expModule && expModule->model == modelFd16Expander;
		Fd16ExpToMainMsg* expMsg = expanderLinked ? (Fd16ExpToMainMsg*) rightExpander.consumerMessage : nullptr;
		if (expMsg && expMsg->anySolo)
			anySolo = true;

		float sendBusL[SENDS] = {};
		float sendBusR[SENDS] = {};
		float masterL = 0.f;
		float masterR = 0.f;
		float stemMono[CHANNELS] = {};
		float returnMono[RETURNS] = {};

		// Smoothing coefficient (short fade to avoid clicks)
		float smooth = clamp(args.sampleTime * 50.f, 0.f, 1.f); // ~20ms

		for (int c = 0; c < CHANNELS; c++) {
			float inL = 0.f, inR = 0.f;
			readStereoInput(inputs[channelInputId(c, CH_IN_LEFT)], inputs[channelInputId(c, CH_IN_RIGHT)], inL, inR);

			float pan = params[channelParamId(c, CH_PAN)].getValue();
			float levelDb = params[channelParamId(c, CH_LEVEL)].getValue();
			float level = (levelDb <= -90.f) ? 0.f : std::pow(10.f, levelDb / 20.f);
			bool muted = params[channelParamId(c, CH_MUTE)].getValue() > 0.5f;
			bool soloed = params[channelParamId(c, CH_SOLO)].getValue() > 0.5f;
			int grp = groupAssign[c];
			bool grpMuted = grp > 0 && groupIsMuted(grp);
			bool grpSolo = grp > 0 && groupIsSolo(grp);
			bool active = !muted && !grpMuted && (!anySolo || soloed || grpSolo);

			float targetGain = active ? level * (grp > 0 ? groupLevelGain(grp) : 1.f) : 0.f;
			channelGainSmooth[c] += (targetGain - channelGainSmooth[c]) * smooth;
			float gain = channelGainSmooth[c];

			float panL = 0.f, panR = 0.f;
			applyPan(inL, inR, pan, panL, panR);
			float chL = panL * gain;
			float chR = panR * gain;
			stemMono[c] = (chL + chR) * 0.5f;

			// Direct outs (post-fader, post-pan, post-mute/solo; pre-master FX)
			outputs[channelDirectOutputId(c, CH_OUT_LEFT)].setVoltage(sanitize(chL));
			outputs[channelDirectOutputId(c, CH_OUT_RIGHT)].setVoltage(sanitize(chR));

			masterL += chL;
			masterR += chR;

			// Post-fader sends
			for (int s = 0; s < SENDS; s++) {
				float sendDb = params[channelSendParamId(c, s)].getValue();
				if (sendDb <= -90.f)
					continue;
				float sendLevel = std::pow(10.f, sendDb / 20.f);
				sendBusL[s] += chL * sendLevel;
				sendBusR[s] += chR * sendLevel;
			}
		}

		// Expander channels (17-32) into the master bus and send buses.
		if (expMsg) {
			for (int c = 0; c < CHANNELS; c++) {
				masterL += sanitize(expMsg->mixL[c]);
				masterR += sanitize(expMsg->mixR[c]);
				for (int s = 0; s < SENDS; s++) {
					sendBusL[s] += sanitize(expMsg->sendL[c][s]);
					sendBusR[s] += sanitize(expMsg->sendR[c][s]);
				}
			}
		}

		// Send outputs
		for (int s = 0; s < SENDS; s++) {
			outputs[returnOutputId(s, RET_OUT_SEND_LEFT)].setVoltage(sendBusL[s]);
			outputs[returnOutputId(s, RET_OUT_SEND_RIGHT)].setVoltage(sendBusR[s]);
		}

		// Returns into master
		for (int r = 0; r < RETURNS; r++) {
			float retL = 0.f, retR = 0.f;
			readStereoInput(inputs[returnInputId(r, RET_IN_LEFT)], inputs[returnInputId(r, RET_IN_RIGHT)], retL, retR);
			bool muted = params[returnParamId(r, RET_MUTE)].getValue() > 0.5f;
			float levelDb = params[returnParamId(r, RET_LEVEL)].getValue();
			float level = (levelDb <= -90.f) ? 0.f : std::pow(10.f, levelDb / 20.f);
			float target = muted ? 0.f : level;
			returnGainSmooth[r] += (target - returnGainSmooth[r]) * smooth;
			float g = returnGainSmooth[r];
			float rL = retL * g;
			float rR = retR * g;
			returnMono[r] = (rL + rR) * 0.5f;
			masterL += rL;
			masterR += rR;
		}

		// Master processing (optional): compressor then warmth, then master level.
		float compAmount = params[MASTER_COMPRESSOR_PARAM].getValue();
		if (compAmount > 0.0001f) {
			// Scale VCV levels (~±5V) down for ButterComp2-style processing, then scale back up.
			masterL *= 0.2f;
			masterR *= 0.2f;
			processMasterCompressor(masterL, masterR, compAmount, args.sampleRate);
			masterL *= 5.f;
			masterR *= 5.f;
		}

		float warmth = params[MASTER_WARMTH_PARAM].getValue();
		if (warmth > 0.0001f) {
			masterL = applyWarmth(masterL / 5.f, warmth) * 5.f;
			masterR = applyWarmth(masterR / 5.f, warmth) * 5.f;
		}

		// Master output
		bool masterMuted = params[MASTER_MUTE_PARAM].getValue() > 0.5f;
		float masterLevelDb = params[MASTER_LEVEL_PARAM].getValue();
		float masterLevel = (masterLevelDb <= -90.f) ? 0.f : std::pow(10.f, masterLevelDb / 20.f);
		float masterTarget = masterMuted ? 0.f : masterLevel;
		masterGainSmooth += (masterTarget - masterGainSmooth) * smooth;
		float outL = masterL * masterGainSmooth;
		float outR = masterR * masterGainSmooth;

		// Gentle overload protection (default on): soft-limit extreme peaks.
		if (params[MASTER_PROTECTION_PARAM].getValue() > 0.5f) {
			outL = 10.f * std::tanh(outL / 10.f);
			outR = 10.f * std::tanh(outR / 10.f);
		}

		outL = sanitize(outL);
		outR = sanitize(outR);
		outputs[MASTER_LEFT_OUTPUT].setVoltage(outL);
		outputs[MASTER_RIGHT_OUTPUT].setVoltage(outR);

		// Polyphonic recording output
		int polyCh = 0;
		auto setPoly = [&](float v) {
			if (polyCh < 16) outputs[POLY_RECORD_OUTPUT].setVoltage(sanitize(v), polyCh);
			polyCh++;
		};
		switch (polyRecordMode) {
			case POLY_REC_MASTER_STEREO:
				setPoly(outL);
				setPoly(outR);
				break;
			case POLY_REC_STEMS_1_16:
				for (int c = 0; c < 16; c++) setPoly(stemMono[c]);
				break;
			case POLY_REC_RETURNS_ONLY:
				for (int r = 0; r < 4; r++) setPoly(returnMono[r]);
				break;
			case POLY_REC_MASTER_STEMS_RETURNS:
				for (int c = 0; c < 10; c++) setPoly(stemMono[c]);
				for (int r = 0; r < 4; r++) setPoly(returnMono[r]);
				setPoly(outL);
				setPoly(outR);
				break;
			case POLY_REC_OFF:
			default:
				break;
		}
		outputs[POLY_RECORD_OUTPUT].setChannels(polyCh);

		// Report our own solo state to the expander (one-sample delay).
		if (expanderLinked) {
			auto* outMsg = (Fd16MainToExpMsg*) expModule->getLeftExpander().producerMessage;
			if (outMsg) {
				outMsg->anySolo = ownAnySolo || groupAnySolo;
				for (int ci = 0; ci < CHANNELS; ci++) {
					int g = groupAssign[CHANNELS + ci];
					outMsg->groupGain[ci] = (g > 0) ? groupLevelGain(g) : 1.f;
					outMsg->groupMuted[ci] = (g > 0) && groupIsMuted(g);
					outMsg->groupSolo[ci] = (g > 0) && groupIsSolo(g);
				}
				expModule->getLeftExpander().requestMessageFlip();
			}
		}
	}
};

struct Fd16Widget : ModuleWidget {
	Fd16Widget(Fd16* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Fd16.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, box.size.y - 2 * RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, box.size.y - 2 * RACK_GRID_WIDTH)));

		// Layout (Chunk 5 redesign, 2026-12-12): top band (Selected + Master)
		// first, then 16 channel strips, returns, channel groups. RackAccess
		// panel order is row-wise across strips (documented mixer exception);
		// creation order is top-band, then per-strip. Param IDs are stable and
		// must never be renumbered to match tab order; new params append at
		// the end of the ID layout.
		// Top band: Selected channel + Master section (early, panel + creation first)
		addParam(createParamCentered<RoundSmallBlackKnob>(Vec(60.f, 28.f), module, Fd16::SELECTED_CHANNEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(150.f, 28.f), module, Fd16::MASTER_COMPRESSOR_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(240.f, 28.f), module, Fd16::MASTER_WARMTH_PARAM));
		addParam(createParamCentered<RoundLargeBlackKnob>(Vec(330.f, 28.f), module, Fd16::MASTER_LEVEL_PARAM));
		addParam(createParamCentered<CKSS>(Vec(420.f, 28.f), module, Fd16::MASTER_MUTE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(510.f, 28.f), module, Fd16::MASTER_PROTECTION_PARAM));
		addOutput(createOutputCentered<PJ301MPort>(Vec(60.f, 52.f), module, Fd16::MASTER_LEFT_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(150.f, 52.f), module, Fd16::MASTER_RIGHT_OUTPUT));
		addParam(createParamCentered<RoundSmallBlackKnob>(Vec(240.f, 52.f), module, Fd16::POLY_RECORD_MODE_PARAM));
		addOutput(createOutputCentered<PJ301MPort>(Vec(330.f, 52.f), module, Fd16::POLY_RECORD_OUTPUT));

		const float startX = 14.f;
		const float colW = 18.f;

		for (int c = 0; c < Fd16::CHANNELS; c++) {
			float x = startX + c * colW;

			// Inputs
			addInput(createInputCentered<PJ301MPort>(Vec(x, 66.f), module, Fd16::channelInputId(c, Fd16::CH_IN_LEFT)));
			addInput(createInputCentered<PJ301MPort>(Vec(x, 78.f), module, Fd16::channelInputId(c, Fd16::CH_IN_RIGHT)));

			// Pan, Level
			addParam(createParamCentered<RoundSmallBlackKnob>(Vec(x, 92.f), module, Fd16::channelParamId(c, Fd16::CH_PAN)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(x, 106.f), module, Fd16::channelParamId(c, Fd16::CH_LEVEL)));

			// Mute, Solo
			addParam(createParamCentered<CKSS>(Vec(x - 4.f, 120.f), module, Fd16::channelParamId(c, Fd16::CH_MUTE)));
			addParam(createParamCentered<CKSS>(Vec(x + 4.f, 120.f), module, Fd16::channelParamId(c, Fd16::CH_SOLO)));

			// Sends 1-4
			for (int s = 0; s < Fd16::SENDS; s++) {
				float sy = 134.f + s * 8.f;
				addParam(createParamCentered<Trimpot>(Vec(x, sy), module, Fd16::channelSendParamId(c, s)));
			}

			// Direct outs (post-fader, post-pan, post-mute/solo)
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, 166.f), module, Fd16::channelDirectOutputId(c, Fd16::CH_OUT_LEFT)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, 176.f), module, Fd16::channelDirectOutputId(c, Fd16::CH_OUT_RIGHT)));
		}

		// Returns
		for (int r = 0; r < Fd16::RETURNS; r++) {
			float x = 320.f + r * 36.f;
			float y = 72.f;
			addInput(createInputCentered<PJ301MPort>(Vec(x, y), module, Fd16::returnInputId(r, Fd16::RET_IN_LEFT)));
			addInput(createInputCentered<PJ301MPort>(Vec(x, y + 10.f), module, Fd16::returnInputId(r, Fd16::RET_IN_RIGHT)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(x, y + 24.f), module, Fd16::returnParamId(r, Fd16::RET_LEVEL)));
			addParam(createParamCentered<CKSS>(Vec(x, y + 36.f), module, Fd16::returnParamId(r, Fd16::RET_MUTE)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, y + 48.f), module, Fd16::returnOutputId(r, Fd16::RET_OUT_SEND_LEFT)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, y + 58.f), module, Fd16::returnOutputId(r, Fd16::RET_OUT_SEND_RIGHT)));
		}

		// Master/utility controls moved to the top band above (Chunk 5 redesign).

		// Channel groups strip (appended panel area below the master row).
		for (int g = 1; g <= Fd16::GROUP_COUNT; g++) {
			float gx = 25.f + (float)(g - 1) * 132.f;
			addParam(createParamCentered<RoundBlackKnob>(Vec(gx + 20.f, 198.f), module, Fd16::groupLevelParamId(g)));
			addParam(createParamCentered<CKSS>(Vec(gx + 58.f, 198.f), module, Fd16::groupMuteParamId(g)));
			addParam(createParamCentered<CKSS>(Vec(gx + 84.f, 198.f), module, Fd16::groupSoloParamId(g)));
		}
	}

	void step() override {
		ModuleWidget::step();
		if (auto* m = dynamic_cast<Fd16*>(module)) {
			if (m->renamePending && !m->renameFieldPtr.get()) {
				int c = m->renamePendingChannel;
				std::string txt = m->renamePendingText;
				m->renamePending = false;
				m->renameFieldPtr.set(NULL);
				m->commitChannelRename(c, txt);
			}
			if (!m->bridgeCapsWritten && !m->bridge.moduleId().empty()) {
				m->bridge.writeCaps();
				m->syncBridgeNames();
				m->bridgeCapsWritten = true;
			}
			m->bridge.step(system::getTime());
		}
	}

	void appendContextMenu(Menu* menu) override {
		Fd16* module = getModule<Fd16>();
		if (!module)
			return;

		menu->addChild(new MenuSeparator);
		{
			int selChannel = module->getSelectedChannel();
		struct Fd16NameField : ui::TextField {
			Fd16* module = nullptr;
			int channel = -1;
			void onChange(const ChangeEvent& e) override {
				ui::TextField::onChange(e);
				if (module) {
					module->renamePending = true;
					module->renamePendingChannel = channel;
					module->renamePendingText = text;
					module->renameFieldPtr = this;
				}
			}
			void onSelectKey(const event::SelectKey& e) override {
				if (e.action == GLFW_PRESS && (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER)) {
					if (module && channel >= 0) {
							module->renamePending = false;
						module->commitChannelRename(channel, text);
					}
					ui::MenuOverlay* overlay = getAncestorOfType<ui::MenuOverlay>();
					if (overlay) overlay->requestDelete();
					e.consume(this);
					return;
				}
				if (e.key == GLFW_KEY_ESCAPE) {
					if (module)
						module->renamePending = false;
					ui::MenuOverlay* overlay = getAncestorOfType<ui::MenuOverlay>();
					if (overlay) overlay->requestDelete();
					e.consume(this);
					return;
				}
				ui::TextField::onSelectKey(e);
			}
		};
			Fd16NameField* nameField = new Fd16NameField;
			nameField->box.size.x = 220.f;
			nameField->module = module;
			nameField->channel = selChannel;
			nameField->text = module->channelNames[selChannel];
			nameField->placeholder = string::f("Rename Channel %d", selChannel + 1);
			menu->addChild(nameField);
		}
		menu->addChild(createSubmenuItem("Channel groups", "", [=](Menu* sub) {
			for (int g = 1; g <= Fd16::GROUP_COUNT; g++) {
				int count = module->groupMemberCount(g);
				sub->addChild(createSubmenuItem(
					string::f("Group %d (%d channel%s)", g, count, count == 1 ? "" : "s"), "",
					[=](Menu* sub2) {
						for (int ch = 0; ch < Fd16::TOTAL_CHANNELS; ch++) {
							bool assigned = module->groupAssign[ch] == g;
							sub2->addChild(createMenuItem(
								string::f("Channel %d", ch + 1), assigned ? "\u2713" : "",
								[=]() {
									json_t* oldJ = module->toJson();
									module->groupAssign[ch] = assigned ? 0 : g;
									history::ModuleChange* h = new history::ModuleChange;
									h->name = "assign channel group";
									h->moduleId = module->id;
									h->oldModuleJ = oldJ;
									h->newModuleJ = module->toJson();
									APP->history->push(h);
								}));
						}
					}));
			}
		}));
		menu->addChild(createMenuLabel("Channel copy/paste (uses Selected channel)"));

		menu->addChild(createMenuItem("Copy selected channel settings", "", [=]() {
			module->copySelectedChannelSettings();
		}));

		menu->addChild(createMenuItem("Paste to selected channel settings", "", [=]() {
			if (!module->channelClipboardHasData)
				return;
			history::ModuleChange* h = new history::ModuleChange;
			h->moduleId = module->id;
			h->oldModuleJ = module->toJson();
			module->pasteSelectedChannelSettings();
			h->newModuleJ = module->toJson();
			APP->history->push(h);
		}));

		menu->addChild(createMenuItem("Copy selected channel sends", "", [=]() {
			module->copySelectedChannelSends();
		}));

		menu->addChild(createMenuItem("Paste to selected channel sends", "", [=]() {
			if (!module->sendClipboardHasData)
				return;
			history::ModuleChange* h = new history::ModuleChange;
			h->moduleId = module->id;
			h->oldModuleJ = module->toJson();
			module->pasteSelectedChannelSends();
			h->newModuleJ = module->toJson();
			APP->history->push(h);
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Export mixer config (JSON)...", "", [=]() {
			module->exportConfigDialog();
		}));
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Polyphonic recording out"));

		struct ModeItem {
			const char* name;
			Fd16::PolyRecordMode mode;
		};
		static const ModeItem modes[] = {
			{"Off", Fd16::POLY_REC_OFF},
			{"Stereo Master Mix only (Master Left, Master Right)", Fd16::POLY_REC_MASTER_STEREO},
			{"1-16 stems (Channels 1-16 post-fader mono)", Fd16::POLY_REC_STEMS_1_16},
			{"Returns only (Returns 1-4 post-fader mono)", Fd16::POLY_REC_RETURNS_ONLY},
			{"Master, stems, and returns (Channels 1-10 post-fader mono, Returns 1-4 post-fader mono, Master Left, Master Right)", Fd16::POLY_REC_MASTER_STEMS_RETURNS},
		};
		for (const auto& m : modes) {
			menu->addChild(createCheckMenuItem(m.name, "", [=]() { return module->polyRecordMode == m.mode; }, [=]() {
				module->params[Fd16::POLY_RECORD_MODE_PARAM].setValue((float) m.mode);
				module->polyRecordMode = m.mode;
			}));
		}

		menu->addChild(createMenuItem("Import mixer config (JSON)...", "", [=]() {
			json_t* oldJ = module->toJson();
			bool ok = module->importConfigDialog();
			if (!ok) {
				json_decref(oldJ);
				return;
			}
			history::ModuleChange* h = new history::ModuleChange;
			h->moduleId = module->id;
			h->oldModuleJ = oldJ;
			h->newModuleJ = module->toJson();
			APP->history->push(h);
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Reset mixer config", "", [=]() {
			history::ModuleChange* h = new history::ModuleChange;
			h->moduleId = module->id;
			h->oldModuleJ = module->toJson();
			module->resetMixerConfig();
			h->newModuleJ = module->toJson();
			APP->history->push(h);
		}));
	}
};

Model* modelFd16 = createModel<Fd16, Fd16Widget>("Fd16");
