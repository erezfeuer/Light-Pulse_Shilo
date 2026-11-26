# Red and white light pulse controller

A Hebrew University photosynthesis lab has a working two-channel bench lamp. Its operator can change red and white intensity independently. The next job is to add repeatable light pulses using the existing Arduino Uno R3, 16×2 screen, two push encoders, driver electronics and lamp head.

## Start on the development computer

Extract the ZIP, open this folder in Codex, and paste the prompt in [START-HERE.md](START-HERE.md). The folder can be the root of the new GitHub repository. The handoff includes the engineer's complete source, the investigation, and the hardware photographs. The running binary has yet to be backed up or compared. No replacement firmware has been uploaded or tested.

| Read | What it contains |
| --- | --- |
| [Original sketch](reference/Dimmer__Faculta.ino.ino) | Exact file received, including double extension, comments and original line endings |
| [Hardware and firmware](docs/hardware-and-firmware.md) | Pin table, board markings, code walkthrough, timing issue, observed vs inferred behavior |
| [Pulse protocols and bench work](docs/pulse-protocols.md) | Controls, examples, open experimental decisions, acceptance checks and development sequence |
| [Photo index](photos/README.md) | All 22 photos, arranged by subject with links |
| [Conversation](docs/conversation.md) | Project dialogue in order, including early conclusions that were revised after direct inspection |
| [Checksums](SHA256SUMS) | SHA-256 of every other file in the package |

When the notes and an early reply differ, use the bench observations and the latest pin count in the hardware notes. The included sketch documents one version. Reflashing it could lose the currently observed behavior.
