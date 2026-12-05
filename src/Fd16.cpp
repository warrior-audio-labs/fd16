#include "plugin.hpp"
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
			float v = getValue();
			if (v <= 0.00001f)
				return -120.f;
			return 20.f * std::log10(v);
		}
		void setDisplayValue(float displayValue) override {
			if (displayValue <= -120.f)
				setValue(getMinValue());
			else
				setValue(clamp(std::pow(10.f, displayValue / 20.f), getMinValue(), getMaxValue()));
		}
		std::string getUnit() override {
			return " dB";
		}
		std::string getDisplayValueString() override {
			float v = getValue();
			if (v <= 0.00001f)
				return "-inf";
			return string::f("%.1f", 20.f * std::log10(v));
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
	static constexpr int NUM_PARAMS = SELECTED_CHANNEL_PARAM + 1;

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

	// Outputs: send outputs grouped by return, then master
	enum ReturnOutput {
		RET_OUT_SEND_LEFT = 0,
		RET_OUT_SEND_RIGHT,
		RET_OUTPUT_COUNT
	};
	static constexpr int SEND_OUTPUTS_BASE = 0;
	static constexpr int MASTER_LEFT_OUTPUT = SEND_OUTPUTS_BASE + RETURNS * RET_OUTPUT_COUNT;
	static constexpr int MASTER_RIGHT_OUTPUT = MASTER_LEFT_OUTPUT + 1;
	static constexpr int NUM_OUTPUTS = MASTER_RIGHT_OUTPUT + 1;

	static constexpr int returnOutputId(int ret, int output) {
		return SEND_OUTPUTS_BASE + ret * RET_OUTPUT_COUNT + output;
	}

	enum LightIds {
		NUM_LIGHTS
	};

	// Click-safe smoothing
	float channelGainSmooth[CHANNELS] = {};
	float returnGainSmooth[RETURNS] = {};
	float masterGainSmooth = 1.f;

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

	ChannelSettings channelClipboard;
	bool channelClipboardHasData = false;
	float sendClipboard[SENDS] = {0.f, 0.f, 0.f, 0.f};
	bool sendClipboardHasData = false;

	Fd16() {
		config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

		for (int c = 0; c < CHANNELS; c++) {
			int n = c + 1;
			configParam(channelParamId(c, CH_PAN), -1.f, 1.f, 0.f, string::f("Channel %d pan", n), "", 0.f, 1.f);
			configParam<GainDbParamQuantity>(channelParamId(c, CH_LEVEL), std::pow(10.f, -90.f / 20.f), std::pow(10.f, 90.f / 20.f), 1.f, string::f("Channel %d level", n));
			configSwitch(channelParamId(c, CH_MUTE), 0.f, 1.f, 0.f, string::f("Channel %d mute", n), {"Off", "On"});
			configSwitch(channelParamId(c, CH_SOLO), 0.f, 1.f, 0.f, string::f("Channel %d solo", n), {"Off", "On"});

			for (int s = 0; s < SENDS; s++) {
				configParam<GainDbParamQuantity>(channelSendParamId(c, s), 0.f, std::pow(10.f, 90.f / 20.f), 0.f, string::f("Channel %d send %d level", n, s + 1));
			}

			configInput(channelInputId(c, CH_IN_LEFT), string::f("Channel %d left/mono input", n));
			configInput(channelInputId(c, CH_IN_RIGHT), string::f("Channel %d right input", n));

			channelGainSmooth[c] = 1.f;
		}

		for (int r = 0; r < RETURNS; r++) {
			int n = r + 1;
			configParam<GainDbParamQuantity>(returnParamId(r, RET_LEVEL), std::pow(10.f, -90.f / 20.f), std::pow(10.f, 90.f / 20.f), 1.f, string::f("Return %d level", n));
			configSwitch(returnParamId(r, RET_MUTE), 0.f, 1.f, 0.f, string::f("Return %d mute", n), {"Off", "On"});
			configInput(returnInputId(r, RET_IN_LEFT), string::f("Return %d left/mono input", n));
			configInput(returnInputId(r, RET_IN_RIGHT), string::f("Return %d right input", n));
			configOutput(returnOutputId(r, RET_OUT_SEND_LEFT), string::f("Send %d left/mono output", n));
			configOutput(returnOutputId(r, RET_OUT_SEND_RIGHT), string::f("Send %d right output", n));
			returnGainSmooth[r] = 1.f;
		}

		configParam(MASTER_COMPRESSOR_PARAM, 0.f, 1.f, 0.f, "Master compressor", "%", 0.f, 100.f);
		configParam(MASTER_WARMTH_PARAM, 0.f, 1.f, 0.f, "Master warmth drive", "%", 0.f, 100.f);
		configParam<GainDbParamQuantity>(MASTER_LEVEL_PARAM, std::pow(10.f, -90.f / 20.f), std::pow(10.f, 90.f / 20.f), 1.f, "Master level");
		configSwitch(MASTER_MUTE_PARAM, 0.f, 1.f, 0.f, "Master mute", {"Off", "On"});
		configSwitch(MASTER_PROTECTION_PARAM, 0.f, 1.f, 1.f, "Master output protection", {"Off", "On"});
		configParam<SelectedChannelQuantity>(SELECTED_CHANNEL_PARAM, 0.f, CHANNELS - 1, 0.f, "Selected channel");
		paramQuantities[SELECTED_CHANNEL_PARAM]->snapEnabled = true;
		configOutput(MASTER_LEFT_OUTPUT, "Master left output");
		configOutput(MASTER_RIGHT_OUTPUT, "Master right output");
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

	void setChannelSettings(int c, const ChannelSettings& s) {
		if (c < 0 || c >= CHANNELS)
			return;
		params[channelParamId(c, CH_PAN)].setValue(clamp(s.pan, -1.f, 1.f));
		params[channelParamId(c, CH_LEVEL)].setValue(clamp(s.level, std::pow(10.f, -90.f / 20.f), std::pow(10.f, 90.f / 20.f)));
		params[channelParamId(c, CH_MUTE)].setValue(clamp(s.mute, 0.f, 1.f));
		params[channelParamId(c, CH_SOLO)].setValue(clamp(s.solo, 0.f, 1.f));
		for (int i = 0; i < SENDS; i++)
			params[channelSendParamId(c, i)].setValue(clamp(s.sends[i], 0.f, std::pow(10.f, 90.f / 20.f)));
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
			params[channelSendParamId(c, i)].setValue(clamp(sendClipboard[i], 0.f, std::pow(10.f, 90.f / 20.f)));
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "formatVersion", json_integer(1));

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

		json_object_set_new(rootJ, "selectedChannel", json_integer(getSelectedChannel()));
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ)
			return;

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
				if (levelJ) params[channelParamId((int)c, CH_LEVEL)].setValue(clamp((float) json_number_value(levelJ), std::pow(10.f, -90.f / 20.f), std::pow(10.f, 90.f / 20.f)));
				if (muteJ) params[channelParamId((int)c, CH_MUTE)].setValue(json_is_true(muteJ) ? 1.f : 0.f);
				if (soloJ) params[channelParamId((int)c, CH_SOLO)].setValue(json_is_true(soloJ) ? 1.f : 0.f);
				json_t* sendsJ = json_object_get(chJ, "sends");
				if (sendsJ && json_is_array(sendsJ)) {
					size_t sn = std::min((size_t) SENDS, json_array_size(sendsJ));
					for (size_t i = 0; i < sn; i++) {
						json_t* v = json_array_get(sendsJ, i);
						if (v)
							params[channelSendParamId((int)c, (int)i)].setValue(clamp((float) json_number_value(v), 0.f, std::pow(10.f, 90.f / 20.f)));
					}
				}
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
				if (levelJ) params[returnParamId((int)r, RET_LEVEL)].setValue(clamp((float) json_number_value(levelJ), std::pow(10.f, -90.f / 20.f), std::pow(10.f, 90.f / 20.f)));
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
			if (levelJ) params[MASTER_LEVEL_PARAM].setValue(clamp((float) json_number_value(levelJ), std::pow(10.f, -90.f / 20.f), std::pow(10.f, 90.f / 20.f)));
			if (muteJ) params[MASTER_MUTE_PARAM].setValue(json_is_true(muteJ) ? 1.f : 0.f);
			if (protJ) params[MASTER_PROTECTION_PARAM].setValue(json_is_true(protJ) ? 1.f : 0.f);
		}

		json_t* selectedJ = json_object_get(rootJ, "selectedChannel");
		if (selectedJ)
			params[SELECTED_CHANNEL_PARAM].setValue((float) clamp((int) json_integer_value(selectedJ), 0, CHANNELS - 1));
	}

	void exportConfigDialog() {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "plugin", json_string("fd16"));
		json_object_set_new(rootJ, "module", json_string("fd16"));
		json_object_set_new(rootJ, "formatVersion", json_integer(1));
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
			params[channelParamId(c, CH_LEVEL)].setValue(1.f);
			params[channelParamId(c, CH_MUTE)].setValue(0.f);
			params[channelParamId(c, CH_SOLO)].setValue(0.f);
			for (int s = 0; s < SENDS; s++)
				params[channelSendParamId(c, s)].setValue(0.f);
		}
		for (int r = 0; r < RETURNS; r++) {
			params[returnParamId(r, RET_LEVEL)].setValue(1.f);
			params[returnParamId(r, RET_MUTE)].setValue(0.f);
		}
		params[MASTER_COMPRESSOR_PARAM].setValue(0.f);
		params[MASTER_WARMTH_PARAM].setValue(0.f);
		params[MASTER_LEVEL_PARAM].setValue(1.f);
		params[MASTER_MUTE_PARAM].setValue(0.f);
		params[MASTER_PROTECTION_PARAM].setValue(1.f);
		params[SELECTED_CHANNEL_PARAM].setValue(0.f);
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
		// Solo-in-place: if any channel solo is active, only soloed channels pass.
		bool anySolo = false;
		for (int c = 0; c < CHANNELS; c++) {
			if (params[channelParamId(c, CH_SOLO)].getValue() > 0.5f) {
				anySolo = true;
				break;
			}
		}

		float sendBusL[SENDS] = {};
		float sendBusR[SENDS] = {};
		float masterL = 0.f;
		float masterR = 0.f;

		// Smoothing coefficient (short fade to avoid clicks)
		float smooth = clamp(args.sampleTime * 50.f, 0.f, 1.f); // ~20ms

		for (int c = 0; c < CHANNELS; c++) {
			float inL = 0.f, inR = 0.f;
			readStereoInput(inputs[channelInputId(c, CH_IN_LEFT)], inputs[channelInputId(c, CH_IN_RIGHT)], inL, inR);

			float pan = params[channelParamId(c, CH_PAN)].getValue();
			float level = params[channelParamId(c, CH_LEVEL)].getValue();
			bool muted = params[channelParamId(c, CH_MUTE)].getValue() > 0.5f;
			bool soloed = params[channelParamId(c, CH_SOLO)].getValue() > 0.5f;
			bool active = !muted && (!anySolo || soloed);

			float targetGain = active ? level : 0.f;
			channelGainSmooth[c] += (targetGain - channelGainSmooth[c]) * smooth;
			float gain = channelGainSmooth[c];

			float panL = 0.f, panR = 0.f;
			applyPan(inL, inR, pan, panL, panR);
			float chL = panL * gain;
			float chR = panR * gain;

			masterL += chL;
			masterR += chR;

			// Post-fader sends
			for (int s = 0; s < SENDS; s++) {
				float sendLevel = params[channelSendParamId(c, s)].getValue();
				if (sendLevel <= 0.f)
					continue;
				sendBusL[s] += chL * sendLevel;
				sendBusR[s] += chR * sendLevel;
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
			float level = params[returnParamId(r, RET_LEVEL)].getValue();
			float target = muted ? 0.f : level;
			returnGainSmooth[r] += (target - returnGainSmooth[r]) * smooth;
			float g = returnGainSmooth[r];
			masterL += retL * g;
			masterR += retR * g;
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
		float masterTarget = masterMuted ? 0.f : params[MASTER_LEVEL_PARAM].getValue();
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
	}
};

struct Fd16Widget : ModuleWidget {
	Fd16Widget(Fd16* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Fd16.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// Layout: 16 channel strips in 2 rows of 8, returns and master on right.
		// Group order is preserved by add order: Ch1..Ch16, Ret1..Ret4, Master.
		const float startX = 20.f;
		const float colW = 34.f;

		for (int c = 0; c < Fd16::CHANNELS; c++) {
			int col = c % 8;
			int row = c / 8;
			float x = startX + col * colW;
			float yBase = (row == 0) ? 24.f : 80.f;

			// Inputs
			addInput(createInputCentered<PJ301MPort>(Vec(x, yBase), module, Fd16::channelInputId(c, Fd16::CH_IN_LEFT)));
			addInput(createInputCentered<PJ301MPort>(Vec(x, yBase + 8.f), module, Fd16::channelInputId(c, Fd16::CH_IN_RIGHT)));

			// Pan, Level
			addParam(createParamCentered<RoundSmallBlackKnob>(Vec(x, yBase + 18.f), module, Fd16::channelParamId(c, Fd16::CH_PAN)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(x, yBase + 28.f), module, Fd16::channelParamId(c, Fd16::CH_LEVEL)));

			// Mute, Solo
			addParam(createParamCentered<CKSS>(Vec(x - 6.f, yBase + 38.f), module, Fd16::channelParamId(c, Fd16::CH_MUTE)));
			addParam(createParamCentered<CKSS>(Vec(x + 6.f, yBase + 38.f), module, Fd16::channelParamId(c, Fd16::CH_SOLO)));

			// Sends 1-4 (compact 2x2)
			for (int s = 0; s < Fd16::SENDS; s++) {
				float sx = x + ((s % 2) == 0 ? -6.f : 6.f);
				float sy = yBase + 48.f + (s / 2) * 8.f;
				addParam(createParamCentered<Trimpot>(Vec(sx, sy), module, Fd16::channelSendParamId(c, s)));
			}
		}

		// Returns
		for (int r = 0; r < Fd16::RETURNS; r++) {
			float x = 308.f + r * 36.f;
			float y = 28.f;
			addInput(createInputCentered<PJ301MPort>(Vec(x, y), module, Fd16::returnInputId(r, Fd16::RET_IN_LEFT)));
			addInput(createInputCentered<PJ301MPort>(Vec(x, y + 10.f), module, Fd16::returnInputId(r, Fd16::RET_IN_RIGHT)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(x, y + 22.f), module, Fd16::returnParamId(r, Fd16::RET_LEVEL)));
			addParam(createParamCentered<CKSS>(Vec(x, y + 32.f), module, Fd16::returnParamId(r, Fd16::RET_MUTE)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, y + 42.f), module, Fd16::returnOutputId(r, Fd16::RET_OUT_SEND_LEFT)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, y + 52.f), module, Fd16::returnOutputId(r, Fd16::RET_OUT_SEND_RIGHT)));
		}

		// Master / utility
		float mx = 320.f;
		float my = 96.f;
		addParam(createParamCentered<RoundSmallBlackKnob>(Vec(mx, my), module, Fd16::SELECTED_CHANNEL_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mx + 40.f, my), module, Fd16::MASTER_COMPRESSOR_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(mx + 80.f, my), module, Fd16::MASTER_WARMTH_PARAM));
		addParam(createParamCentered<RoundLargeBlackKnob>(Vec(mx + 125.f, my), module, Fd16::MASTER_LEVEL_PARAM));
		addParam(createParamCentered<CKSS>(Vec(mx + 155.f, my), module, Fd16::MASTER_MUTE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(mx + 175.f, my), module, Fd16::MASTER_PROTECTION_PARAM));
		addOutput(createOutputCentered<PJ301MPort>(Vec(mx + 60.f, my + 20.f), module, Fd16::MASTER_LEFT_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(mx + 110.f, my + 20.f), module, Fd16::MASTER_RIGHT_OUTPUT));
	}

	void appendContextMenu(Menu* menu) override {
		Fd16* module = getModule<Fd16>();
		if (!module)
			return;

		menu->addChild(new MenuSeparator);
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
