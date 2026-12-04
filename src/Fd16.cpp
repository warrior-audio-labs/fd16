#include "plugin.hpp"

struct Fd16 : Module {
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
	static constexpr int MASTER_LEVEL_PARAM = RETURN_PARAMS_BASE + RETURNS * RET_PARAM_COUNT;
	static constexpr int NUM_PARAMS = MASTER_LEVEL_PARAM + 1;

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

	Fd16() {
		config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);

		for (int c = 0; c < CHANNELS; c++) {
			int n = c + 1;
			configParam(channelParamId(c, CH_PAN), -1.f, 1.f, 0.f, string::f("Channel %d pan", n), "", 0.f, 1.f);
			configParam(channelParamId(c, CH_LEVEL), 0.f, 2.f, 1.f, string::f("Channel %d level", n), "", 0.f, 100.f, 0.f);
			configSwitch(channelParamId(c, CH_MUTE), 0.f, 1.f, 0.f, string::f("Channel %d mute", n), {"Off", "On"});
			configSwitch(channelParamId(c, CH_SOLO), 0.f, 1.f, 0.f, string::f("Channel %d solo", n), {"Off", "On"});

			for (int s = 0; s < SENDS; s++) {
				configParam(channelSendParamId(c, s), 0.f, 2.f, 0.f, string::f("Channel %d send %d level", n, s + 1), "", 0.f, 100.f, 0.f);
			}

			configInput(channelInputId(c, CH_IN_LEFT), string::f("Channel %d left/mono input", n));
			configInput(channelInputId(c, CH_IN_RIGHT), string::f("Channel %d right input", n));

			channelGainSmooth[c] = 1.f;
		}

		for (int r = 0; r < RETURNS; r++) {
			int n = r + 1;
			configParam(returnParamId(r, RET_LEVEL), 0.f, 2.f, 1.f, string::f("Return %d level", n), "", 0.f, 100.f, 0.f);
			configSwitch(returnParamId(r, RET_MUTE), 0.f, 1.f, 0.f, string::f("Return %d mute", n), {"Off", "On"});
			configInput(returnInputId(r, RET_IN_LEFT), string::f("Return %d left/mono input", n));
			configInput(returnInputId(r, RET_IN_RIGHT), string::f("Return %d right input", n));
			configOutput(returnOutputId(r, RET_OUT_SEND_LEFT), string::f("Send %d left/mono output", n));
			configOutput(returnOutputId(r, RET_OUT_SEND_RIGHT), string::f("Send %d right output", n));
			returnGainSmooth[r] = 1.f;
		}

		configParam(MASTER_LEVEL_PARAM, 0.f, 2.f, 1.f, "Master level", "", 0.f, 100.f, 0.f);
		configOutput(MASTER_LEFT_OUTPUT, "Master left output");
		configOutput(MASTER_RIGHT_OUTPUT, "Master right output");
	}

	static inline void readStereoInput(Input& leftIn, Input& rightIn, float& left, float& right) {
		bool l = leftIn.isConnected();
		bool r = rightIn.isConnected();
		if (l && r) {
			left = leftIn.getVoltage();
			right = rightIn.getVoltage();
		}
		else if (l) {
			left = right = leftIn.getVoltage();
		}
		else if (r) {
			left = right = rightIn.getVoltage();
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

		// Master output
		float masterTarget = params[MASTER_LEVEL_PARAM].getValue();
		masterGainSmooth += (masterTarget - masterGainSmooth) * smooth;
		outputs[MASTER_LEFT_OUTPUT].setVoltage(masterL * masterGainSmooth);
		outputs[MASTER_RIGHT_OUTPUT].setVoltage(masterR * masterGainSmooth);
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

		// Layout: 16 channel strips in rows of 8, returns and master on right/bottom area.
		// Group order is preserved by add order: Ch1..Ch16, Ret1..Ret4, Master.
		const float startX = 10.f;
		const float startY = 28.f;
		const float colW = 34.f;
		const float rowH = 18.f;

		for (int c = 0; c < Fd16::CHANNELS; c++) {
			int col = c % 8;
			int row = c / 8;
			float x = startX + col * colW;
			float yBase = startY + row * 150.f;

			// Inputs
			addInput(createInputCentered<PJ301MPort>(Vec(x, yBase), module, Fd16::channelInputId(c, Fd16::CH_IN_LEFT)));
			addInput(createInputCentered<PJ301MPort>(Vec(x, yBase + rowH), module, Fd16::channelInputId(c, Fd16::CH_IN_RIGHT)));

			// Pan, Level
			addParam(createParamCentered<RoundSmallBlackKnob>(Vec(x, yBase + rowH * 2 + 6.f), module, Fd16::channelParamId(c, Fd16::CH_PAN)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(x, yBase + rowH * 3 + 10.f), module, Fd16::channelParamId(c, Fd16::CH_LEVEL)));

			// Mute, Solo
			addParam(createParamCentered<CKSS>(Vec(x - 7.f, yBase + rowH * 4 + 14.f), module, Fd16::channelParamId(c, Fd16::CH_MUTE)));
			addParam(createParamCentered<CKSS>(Vec(x + 7.f, yBase + rowH * 4 + 14.f), module, Fd16::channelParamId(c, Fd16::CH_SOLO)));

			// Sends 1-4
			for (int s = 0; s < Fd16::SENDS; s++) {
				addParam(createParamCentered<Trimpot>(Vec(x, yBase + rowH * 5 + 20.f + s * 14.f), module, Fd16::Fd16::channelSendParamId(c, s)));
			}
		}

		// Returns
		for (int r = 0; r < Fd16::RETURNS; r++) {
			float x = startX + (8 * colW) + 20.f + r * 44.f;
			float y = startY;
			addInput(createInputCentered<PJ301MPort>(Vec(x, y), module, Fd16::returnInputId(r, Fd16::RET_IN_LEFT)));
			addInput(createInputCentered<PJ301MPort>(Vec(x, y + rowH), module, Fd16::returnInputId(r, Fd16::RET_IN_RIGHT)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(x, y + rowH * 2 + 8.f), module, Fd16::returnParamId(r, Fd16::RET_LEVEL)));
			addParam(createParamCentered<CKSS>(Vec(x, y + rowH * 3 + 12.f), module, Fd16::returnParamId(r, Fd16::RET_MUTE)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, y + rowH * 4 + 16.f), module, Fd16::returnOutputId(r, Fd16::RET_OUT_SEND_LEFT)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, y + rowH * 5 + 16.f), module, Fd16::returnOutputId(r, Fd16::RET_OUT_SEND_RIGHT)));
		}

		// Master
		float mx = startX + (8 * colW) + 20.f;
		float my = 250.f;
		addParam(createParamCentered<RoundLargeBlackKnob>(Vec(mx + 60.f, my), module, Fd16::MASTER_LEVEL_PARAM));
		addOutput(createOutputCentered<PJ301MPort>(Vec(mx + 20.f, my + 40.f), module, Fd16::MASTER_LEFT_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(mx + 100.f, my + 40.f), module, Fd16::MASTER_RIGHT_OUTPUT));
	}
};

Model* modelFd16 = createModel<Fd16, Fd16Widget>("Fd16");
