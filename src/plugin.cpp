#include "plugin.hpp"

Plugin* pluginInstance;

void init(Plugin* p) {
	pluginInstance = p;

	// Add modules here
	p->addModel(modelFd16);
	p->addModel(modelFd16Expander);

	// Any other plugin initialization may go here.
}
