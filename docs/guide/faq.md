# FAQ

**Nothing plays.**
Check that **MIDI OUT** is set, that the receiving track listens to that port and to the device's **CH**, and that the device isn't **BYPASS**ed or muted with **Pattern on / off**. Press **RUN** on the device to test it without the host.

**It only plays when I press RUN, not with my host's Play.**
Your host probably doesn't send transport to plugins (MPC Beats doesn't). Use MIDI clock: set the host to send **MIDI Clock** to a port and choose that port in **MIDI IN**. See the [MPC Beats guide](../mpc-beats.md).

**Notes play twice.**
**To host** is on and you also use a MIDI port that leads to the same track. Turn one of them off.

**The note I typed jumped to another note.**
Names use **middle C = C3**. `C4` is 72, not 60. You can always type the number instead.

**Can two lanes go to two different instruments?**
A device has one MIDI channel. Use two devices on two channels, one per instrument.
