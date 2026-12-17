#include "plugin.hpp"
#include "Fd16ExpanderMessages.hpp"
#include "MantraBridge.hpp"
#include <cmath>

static inline float fd16ExpSanitize(float x) {
	return std::isfinite(x) ? x : 0.f;
}

struct Fd16ExpGainDbParamQuantity : ParamQuantity {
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

struct Fd16ExpPanParamQuantity : ParamQuantity {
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

// FD16 Expander: channels 17-32. Placed immediately right of FD16, it adds
// sixteen full channel strips whose mix and send contributions are handed
// to the main module through expander messages. Without a linked main
// module its direct outputs still work stand-alone.
struct Fd16Expander : Module {
	static constexpr int CHANNELS = 16;
	static constexpr int FIRST_CHANNEL = 16; // zero-based; spoken 17-32
	static constexpr int SENDS = 4;

	struct GainDbParamQuantity : Fd16ExpGainDbParamQuantity {};
	struct PanParamQuantity : Fd16ExpPanParamQuantity {};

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
	static constexpr int PARAMS_LEN = CHANNELS * CH_PARAM_COUNT;

	enum ChannelInput {
		CH_IN_LEFT = 0,
		CH_IN_RIGHT,
		CH_INPUT_COUNT
	};
	static constexpr int INPUTS_LEN = CHANNELS * CH_INPUT_COUNT;

	enum ChannelOutput {
		CH_OUT_LEFT = 0,
		CH_OUT_RIGHT,
		CH_OUTPUT_COUNT
	};
	static constexpr int OUTPUTS_LEN = CHANNELS * CH_OUTPUT_COUNT;
	enum LightId { LIGHTS_LEN };

	float channelGainSmooth[CHANNELS] = {};
	std::string channelNames[CHANNELS];
	bool renamePending = false;
	int renamePendingChannel = -1;
	std::string renamePendingText;
	rack::WeakPtr<ui::TextField> renameFieldPtr;

	mantra::MantraBridge bridge;
	bool bridgeCapsWritten = false;

	static constexpr int channelParamId(int channel, int param) {
		return channel * CH_PARAM_COUNT + param;
	}
	static constexpr int channelSendParamId(int channel, int send) {
		return channelParamId(channel, CH_SEND1 + send);
	}
	static constexpr int channelInputId(int channel, int input) {
		return channel * CH_INPUT_COUNT + input;
	}
	static constexpr int channelDirectOutputId(int channel, int output) {
		return channel * CH_OUTPUT_COUNT + output;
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
	int spokenChannel(int c) { return FIRST_CHANNEL + c + 1; }
	std::string defaultChannelInputName(int c, int kind) {
		int n = spokenChannel(c);
		return (kind == CH_IN_LEFT)
			? string::f("Channel %d left/mono input", n)
			: string::f("Channel %d right input", n);
	}
	std::string defaultChannelOutputName(int c, int kind) {
		int n = spokenChannel(c);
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
		bridge.setTarget("channel", spokenChannel(c), channelNames[c]);
		bridge.writeNames();
		history::ModuleChange* h = new history::ModuleChange;
		h->name = "rename channel";
		h->moduleId = id;
		h->oldModuleJ = oldJ;
		h->newModuleJ = toJson();
		APP->history->push(h);
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_t* namesJ = json_array();
		for (int c = 0; c < CHANNELS; c++)
			json_array_append_new(namesJ, json_string(channelNames[c].c_str()));
		json_object_set_new(rootJ, "channelNames", namesJ);
		return rootJ;
	}

	void dataFromJson(json_t* rootJ) override {
		if (!rootJ || !json_is_object(rootJ))
			return;
		json_t* namesJ = json_object_get(rootJ, "channelNames");
		if (namesJ && json_is_array(namesJ)) {
			size_t n = std::min((size_t)CHANNELS, json_array_size(namesJ));
			for (size_t c = 0; c < n; c++) {
				json_t* v = json_array_get(namesJ, c);
				if (v && json_is_string(v))
					channelNames[c] = sanitizeChannelName(json_string_value(v));
			}
		}
		refreshChannelPortNames();
		syncBridgeNames();
	}

	Fd16Expander() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		// Message buffers for main-to-expander direction (we receive).
		leftExpander.producerMessage = new Fd16MainToExpMsg();
		leftExpander.consumerMessage = new Fd16MainToExpMsg();

		for (int c = 0; c < CHANNELS; c++) {
			int n = FIRST_CHANNEL + c + 1;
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
		refreshChannelPortNames();
		initBridge();
	}

	void initBridge() {
		bridge.init(this, "FD16", "Fd16Expander", "FD16 Expander");
		bridge.renameKinds = {"channel"};
		bridge.invokeActions = {};
		bridge.onRename = [this](const std::string& kind, int index, const std::string& name, int /*contextIndex*/) -> std::string {
			if (kind != "channel")
				throw std::runtime_error("Unknown rename target.");
			int c = index - (FIRST_CHANNEL + 1);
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
			bridge.setTarget("channel", spokenChannel(c), channelNames[c]);
		bridge.writeNames();
	}

	~Fd16Expander() {
		bridge.removeNames();
		bridge.removeCaps();
		delete (Fd16MainToExpMsg*) leftExpander.producerMessage;
		delete (Fd16MainToExpMsg*) leftExpander.consumerMessage;
	}

	void onReset() override {
		Module::onReset();
		for (int c = 0; c < CHANNELS; c++) {
			channelGainSmooth[c] = 1.f;
			channelNames[c].clear();
		}
		refreshChannelPortNames();
		syncBridgeNames();
	}

	void resetChannels() {
		for (int c = 0; c < CHANNELS; c++) {
			params[channelParamId(c, CH_PAN)].setValue(0.f);
			params[channelParamId(c, CH_LEVEL)].setValue(0.f);
			params[channelParamId(c, CH_MUTE)].setValue(0.f);
			params[channelParamId(c, CH_SOLO)].setValue(0.f);
			for (int s = 0; s < SENDS; s++)
				params[channelSendParamId(c, s)].setValue(-90.f);
			channelGainSmooth[c] = 1.f;
		}
	}

	static inline void readStereoInput(Input& leftIn, Input& rightIn, float& left, float& right) {
		bool l = leftIn.isConnected();
		bool r = rightIn.isConnected();
		if (l && r) {
			left = fd16ExpSanitize(leftIn.getVoltage());
			right = fd16ExpSanitize(rightIn.getVoltage());
		}
		else if (l) {
			left = right = fd16ExpSanitize(leftIn.getVoltage());
		}
		else if (r) {
			left = right = fd16ExpSanitize(rightIn.getVoltage());
		}
		else {
			left = right = 0.f;
		}
	}

	static inline void applyPan(float inL, float inR, float pan, float& outL, float& outR) {
		float p = clamp(pan, -1.f, 1.f);
		float angle = (p + 1.f) * (float(M_PI) * 0.25f);
		float leftGain = std::cos(angle);
		float rightGain = std::sin(angle);
		outL = inL * leftGain;
		outR = inR * rightGain;
	}

	void process(const ProcessArgs& args) override {
		Module* mainMod = leftExpander.module;
		bool linked = mainMod && mainMod->model == modelFd16;
		bool anySoloMain = false;
		float grpGainArr[CHANNELS];
		bool grpMutedArr[CHANNELS] = {};
		bool grpSoloArr[CHANNELS] = {};
		for (int c = 0; c < CHANNELS; c++)
			grpGainArr[c] = 1.f;
		if (linked) {
			auto* inMsg = (Fd16MainToExpMsg*) leftExpander.consumerMessage;
			if (inMsg) {
				anySoloMain = inMsg->anySolo;
				for (int c = 0; c < CHANNELS; c++) {
					float gv = inMsg->groupGain[c];
					grpGainArr[c] = std::isfinite(gv) ? gv : 1.f;
					grpMutedArr[c] = inMsg->groupMuted[c];
					grpSoloArr[c] = inMsg->groupSolo[c];
				}
			}
		}

		bool anySoloExp = false;
		for (int c = 0; c < CHANNELS; c++) {
			if (params[channelParamId(c, CH_SOLO)].getValue() > 0.5f || grpSoloArr[c]) {
				anySoloExp = true;
				break;
			}
		}
		bool anySolo = anySoloMain || anySoloExp;

		float smooth = clamp(args.sampleTime * 50.f, 0.f, 1.f);
		float mixL[CHANNELS] = {};
		float mixR[CHANNELS] = {};
		float sendL[CHANNELS][SENDS] = {};
		float sendR[CHANNELS][SENDS] = {};

		for (int c = 0; c < CHANNELS; c++) {
			float inL = 0.f, inR = 0.f;
			readStereoInput(inputs[channelInputId(c, CH_IN_LEFT)], inputs[channelInputId(c, CH_IN_RIGHT)], inL, inR);

			float pan = params[channelParamId(c, CH_PAN)].getValue();
			float levelDb = params[channelParamId(c, CH_LEVEL)].getValue();
			float level = (levelDb <= -90.f) ? 0.f : std::pow(10.f, levelDb / 20.f);
			bool muted = params[channelParamId(c, CH_MUTE)].getValue() > 0.5f;
			bool soloed = params[channelParamId(c, CH_SOLO)].getValue() > 0.5f;
			bool active = !muted && !grpMutedArr[c] && (!anySolo || soloed || grpSoloArr[c]);

			float targetGain = active ? level * grpGainArr[c] : 0.f;
			channelGainSmooth[c] += (targetGain - channelGainSmooth[c]) * smooth;
			float gain = channelGainSmooth[c];

			float panL = 0.f, panR = 0.f;
			applyPan(inL, inR, pan, panL, panR);
			float chL = panL * gain;
			float chR = panR * gain;

			outputs[channelDirectOutputId(c, CH_OUT_LEFT)].setVoltage(fd16ExpSanitize(chL));
			outputs[channelDirectOutputId(c, CH_OUT_RIGHT)].setVoltage(fd16ExpSanitize(chR));

			mixL[c] = chL;
			mixR[c] = chR;
			for (int s = 0; s < SENDS; s++) {
				float sendDb = params[channelSendParamId(c, s)].getValue();
				if (sendDb <= -90.f)
					continue;
				float sendLevel = std::pow(10.f, sendDb / 20.f);
				sendL[c][s] = chL * sendLevel;
				sendR[c][s] = chR * sendLevel;
			}
		}

		if (linked) {
			auto* outMsg = (Fd16ExpToMainMsg*) mainMod->getRightExpander().producerMessage;
			if (outMsg) {
				for (int c = 0; c < CHANNELS; c++) {
					outMsg->mixL[c] = fd16ExpSanitize(mixL[c]);
					outMsg->mixR[c] = fd16ExpSanitize(mixR[c]);
					for (int s = 0; s < SENDS; s++) {
						outMsg->sendL[c][s] = fd16ExpSanitize(sendL[c][s]);
						outMsg->sendR[c][s] = fd16ExpSanitize(sendR[c][s]);
					}
				}
				outMsg->anySolo = anySoloExp;
				mainMod->getRightExpander().requestMessageFlip();
			}
		}
	}
};

struct Fd16ExpanderWidget : ModuleWidget {
	Fd16ExpanderWidget(Fd16Expander* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Fd16Expander.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));

		const float startX = 14.f;
		const float colW = 18.f;

		for (int c = 0; c < Fd16Expander::CHANNELS; c++) {
			float x = startX + c * colW;

			addInput(createInputCentered<PJ301MPort>(Vec(x, 66.f), module, Fd16Expander::channelInputId(c, Fd16Expander::CH_IN_LEFT)));
			addInput(createInputCentered<PJ301MPort>(Vec(x, 78.f), module, Fd16Expander::channelInputId(c, Fd16Expander::CH_IN_RIGHT)));

			addParam(createParamCentered<RoundSmallBlackKnob>(Vec(x, 92.f), module, Fd16Expander::channelParamId(c, Fd16Expander::CH_PAN)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(x, 106.f), module, Fd16Expander::channelParamId(c, Fd16Expander::CH_LEVEL)));

			addParam(createParamCentered<CKSS>(Vec(x - 4.f, 120.f), module, Fd16Expander::channelParamId(c, Fd16Expander::CH_MUTE)));
			addParam(createParamCentered<CKSS>(Vec(x + 4.f, 120.f), module, Fd16Expander::channelParamId(c, Fd16Expander::CH_SOLO)));

			for (int s = 0; s < Fd16Expander::SENDS; s++) {
				float sy = 134.f + s * 8.f;
				addParam(createParamCentered<Trimpot>(Vec(x, sy), module, Fd16Expander::channelSendParamId(c, s)));
			}

			addOutput(createOutputCentered<PJ301MPort>(Vec(x, 166.f), module, Fd16Expander::channelDirectOutputId(c, Fd16Expander::CH_OUT_LEFT)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(x, 176.f), module, Fd16Expander::channelDirectOutputId(c, Fd16Expander::CH_OUT_RIGHT)));
		}
	}

	void step() override {
		ModuleWidget::step();
		if (auto* m = dynamic_cast<Fd16Expander*>(module)) {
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
		auto* m = dynamic_cast<Fd16Expander*>(module);
		if (!m)
			return;
		menu->addChild(new MenuSeparator);
		struct Fd16ExpNameField : ui::TextField {
			Fd16Expander* module = nullptr;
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
		menu->addChild(createSubmenuItem("Rename channels", "", [=](Menu* sub) {
			for (int c = 0; c < Fd16Expander::CHANNELS; c++) {
				Fd16ExpNameField* nameField = new Fd16ExpNameField;
				nameField->box.size.x = 220.f;
				nameField->module = m;
				nameField->channel = c;
				nameField->text = m->channelNames[c];
				nameField->placeholder = string::f("Rename Channel %d", m->spokenChannel(c));
				sub->addChild(nameField);
			}
		}));
		menu->addChild(createMenuItem("Reset expander channels to defaults", "", [=]() {
			m->resetChannels();
		}));
	}
};

Model* modelFd16Expander = createModel<Fd16Expander, Fd16ExpanderWidget>("Fd16Expander");
