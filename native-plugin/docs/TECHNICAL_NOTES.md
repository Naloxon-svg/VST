# Technical notes and model provenance

## Service-manual findings used for the design

The three manuals describe different signal-generation approaches, so the
plugin keeps the voices selectable and does not represent all three as one
generic oscillator bank.

- **TR-707 service notes:** the voicing board uses custom gate-array timing,
  address counters, multiplexed/dedicated sound ROMs, a DAC, sample-and-hold
  stages, envelope control and later analog filtering/amplification. The
  implementation therefore has a real mono PCM sample path, linear
  interpolation, per-voice start offset and envelope, followed by filtering
  and output coloration. The plugin uses community-recorded sample material
  for its PCM707 engine; it does not contain Roland ROM dumps.
- **TR-808 service manual:** the bass drum uses an active bridged-T resonator
  with a trigger-dependent frequency shift; the snare combines resonant
  components and noise; metallic sounds combine several square-wave sources
  with filtering; the shared hat source is gated differently for closed and
  open sounds; accent changes trigger amplitude. The 808 DSP voices use
  resonant/oscillator/noise combinations, decaying envelopes, accent response
  and nonlinear output stages. They are circuit-inspired approximations, not
  transistor-level simulations. A separate optional sampled TR-808 kit uses
  community-recorded samples; the analog-style engine remains selectable.
- **TR-909 service manual:** voices are explicitly hybrid: analog bass drum,
  snare/toms and percussion coexist with ROM-based hats and cymbals; analog
  voices use oscillator/noise paths, envelopes and VCAs, while sampled voices
  reconstruct their decay shape. The Hybrid909 engine uses recorded hats and
  cymbals with synthesized analog-style voices; a separate Sampled909 mode
  plays the community-recorded sample set across the available drum rows.
  Neither sample set is an official Roland ROM dump.

## Current implementation status

| Area | Status | Provenance |
| --- | --- | --- |
| PCM playback, pitch, decay, start offset | Factory TR-707, TR-808 and TR-909 samples plus per-engine user WAV overrides | Factory sources are community recordings; the 909 source terms prohibit for-profit redistribution |
| 808-family kick, snare, toms, metallic percussion | Implemented as lightweight DSP models | Circuit-inspired approximation, not an exact schematic simulation |
| 909-family analog and sample voice selection | Hybrid 909 plus optional full sampled 909 engine | Simplified hybrid routing and envelopes |
| Sequencer, per-step dynamics and timing | Implemented: probability, accent, swing, ratchets, flams, microtiming, live MIDI capture, and A/B pattern variations | Chain and song modes use an eight-position custom arrangement; chain length selects the active prefix, chain mode loops it, and song mode stops after one pass |
| Arrangement persistence and transport | Custom pattern order is saved in plugin state | Core tests cover pattern order in internal, MIDI-clock, and DAW transport; a processor state round-trip test verifies restoration |
| Mixer, effects, parameter automation | Core controls and host parameters implemented for voice level/pitch/decay/attack/tune/tone/transient/saturation/filter/sample start/pan/sends, master level/drive/width/EQ/compression, delay, reverb, bit reduction and limiting | No tape model or transient designer module yet; effect algorithms are intentionally simple first-pass DSP |
| Factory and user presets | Four selectable factory programs plus user preset, drum-kit, and pattern file save/load | User preset files contain the complete plugin state; kit files contain per-voice controls and samples; pattern files contain one selected slot/variation |
| Sample persistence | User-loaded samples are embedded in DAW state and kit/preset files | Factory sounds are built into the plugin; mono user PCM is stored as Base64-encoded signed 16-bit little-endian data with source sample rate and display name metadata |
| Linux VST3 build | Built successfully with JUCE 9.0.6 | Linux build is a development check, not the requested Windows deliverable |
| Windows VST3 build and validation | Cross-built x64 PE32+ VST3 with a generated `moduleinfo.json`; all three Windows test binaries pass under Wine and the release ZIP includes the source packs and license notes | The JUCE module helper smoke check and Wine tests do not replace a full Steinberg validator run or testing in a native Windows DAW; native MSVC CI is also pending |

The DSP callback uses fixed voice state and preallocated delay buffers. Sample
loading and state restoration run outside the audio callback; the plugin
suspends processing and waits for the active callback to finish before replacing
sample vectors. Embedded PCM16 data is intentionally quantized from the working
float samples to keep the representation endian-independent and portable.
Embedded samples are capped at 12 seconds and 192 kHz per voice, and the full
encoded state is capped at 128 MiB when loading user files. The model
intentionally avoids claiming exact component-level
reproduction. Linear sample interpolation, a compact reverb, a feedback delay,
one-pole master EQ, and a basic bus compressor are initial implementations,
not production mastering processors.

## References

- Roland TR-707 Service Notes:
  https://www.synfo.nl/servicemanuals/Roland/ROLAND_TR-707_SERVICE_NOTES.pdf
- Roland TR-808 Service Manual:
  https://manuals.fdiskc.com/flat/Roland%20TR-808%20Service%20Manual.pdf
- Roland TR-909 Service Manual:
  https://www.polynominal.com/site/studio/gear/drum/roland-tr909/roland-tr909-service-manual.pdf
- JUCE CMake API and plugin example:
  https://github.com/juce-framework/JUCE/tree/9.0.6/examples/CMake/AudioPlugin

## Licensing note

JUCE 9.0.6 is fetched from its upstream repository during CMake configuration.
Review JUCE's current licence terms before distributing the plugin. Original
The included community sample packs keep their original source archives and
notices. The TR-909 pack is free to distribute but not for profit; any build or
distribution containing it must remain non-commercial unless the samples are
replaced with assets licensed for commercial redistribution. See
`assets/factory-packs/FACTORY_SAMPLE_LICENSES.txt`.
