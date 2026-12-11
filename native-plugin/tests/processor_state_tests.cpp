#include "PluginProcessor.h"

#include <cassert>
#include <iostream>

int main() {
  HybridAnalogDrumMachineProcessor source;
  source.core().setArrangementPattern(0, 7);
  source.core().setArrangementPattern(1, 3);
  source.core().setArrangementPattern(2, 6);
  source.core().setArrangementPattern(3, 2);

  juce::MemoryBlock state;
  source.getStateInformation(state);
  assert(state.getSize() > 0);

  HybridAnalogDrumMachineProcessor restored;
  restored.setStateInformation(state.getData(),
                               static_cast<int>(state.getSize()));
  assert(restored.core().arrangementPattern(0) == 7);
  assert(restored.core().arrangementPattern(1) == 3);
  assert(restored.core().arrangementPattern(2) == 6);
  assert(restored.core().arrangementPattern(3) == 2);
  assert(restored.core().arrangementPattern(4) == 4);
  std::cout << "Plugin arrangement state round-trip passed\n";
}
