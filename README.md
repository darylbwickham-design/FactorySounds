# Factory Sounds

**Standalone** — Give vanilla machinery optional start, operating and stop sounds. A settings switch must restore the previous mix. This standalone audio set is proposed work. Leave vanilla ADA enabled when Overtime is absent.

**Public interface to design** — Register named cues with sound asset, audio bus, loop behaviour, concurrency policy, optional subtitle and fallback. Attach a loop to a machine, update intensity from production, stop the loop on shutdown and queue one-shot dialogue. Expose these operations to Blueprint and C++.

**Overtime** — Own the actual ADA scripts and campaign triggers in Overtime. Use Sounds for playback. Preserve current processed voice treatment, native dialogue volume control, the vanilla unlock chime and campaign-only suppression of duplicate onboarding lines. Ensure a client joining late does not replay old milestones.

[Radio.cpp](../../mods/OvertimeDev/Source/Highwater/Private/Radio.cpp) mixes playback and progression. Review WorksVoice.inl, ExpeditionVoice.inl, Design/radio.json, Design/expedition-voice.json and Tools/voice-space.py. Compare [dry masters](../../mods/OvertimeDev/Resources/Voice) with [processed audio](../../Inputs/OvertimeRadio). Use the cue lists to select files.

**Sounds prototype** — One vanilla machine with an opt-in production loop, one independent sample mod binding its own cue and one Overtime milestone line. Verify one loop per machine, no overlap after reload, mute and volume behaviour, subtitles and cleanup after dismantle.
