# A musical companion for the DAW

**Product ambition · v0.1 research brief**

Imagine playing a passage twice, then hearing “The second time, I could still hear the tune when the left hand climbed into the same register. What did you change?” You kept your hands on the piano. You never had to export a take, explain the arrangement or ask someone to listen.

That experience is the goal. The first prototype tests whether the system can hear enough to make that observation credibly.

## Who this is for

Start with one pianist playing a software instrument in Cubase on Windows. They play by ear, improvise, arrange orchestral music for solo piano and often have no written score. They might spend ten minutes on one transition, then play an entire piece without a click. Some days they want help. Other days they simply want an appreciative listener.

The DAW already carries the sound they hear. An insert can listen to a chosen channel while the musician keeps their usual instrument, audio driver, monitoring and recording workflow.

## What would make it worth keeping open?

- **It notices details.** “That little pause before the bass came back made the return feel much bigger” has more value than generic applause.
- **It understands the invitation.** A performer can ask for candid coaching, enjoy encouragement or finish a take in silence. Praise should be specific enough to mean something.
- **It learns the music through listening.** A reference score is optional. A stretched beat may be intentional rubato. A repeated passage may be an experiment.
- **It knows when to wait.** A rest inside a phrase is a poor time to start talking. The player always controls whether the companion listens or intervenes.
- **It earns trust.** The musician knows what leaves the computer, what it costs, what the system remembers and how to stop it.

## First experiment

Can a VST3 insert periodically send overlapping clips of the actual performance to GPT-6.3 Astra and return useful, timely observations without interrupting playback? A continuous local capture feeds discrete requests. A debug log lets us inspect every turn, including a decision to stay quiet.

| Question | Evidence to collect |
| --- | --- |
| Did Astra receive the intended sound? | Compare a controlled change in playing with the model's description and the recorded window boundaries. |
| Does it hear musical detail? | Vary voicing, articulation or dynamics one at a time, without telling the model which changed. |
| Does it follow successive turns? | Compare the same take with recent text context enabled and disabled. Count stale or repeated observations. |
| Does feedback arrive while still relevant? | Compare clip end, first visible text, completion and skipped turns against the playing timeline. |
| Would I use it again? | After a normal practice session, note one moment worth keeping, one distraction and the estimated cost. |

## Boundaries and next decision

For this pass, read text in the editor. Defer spoken interaction, automatic phrase detection, MIDI, scoring, cross-session memory, accompaniment, commercial packaging and visual design. Leave the long-term UI framework open.

If the observations are useful but late, experiment with cadence, window length and reasoning effort. If they are timely but generic, compare prompts and audio examples before adding features. If they are useful and timely, explore when to speak. A functioning API connection alone does not establish that musicians want the product.

## Codex handoff

Read [the prototype specification](02-prototype-spec.md) and [the acceptance checks](03-acceptance.md) before implementing. Build only v0.1. The specification defines behaviour and the checks define evidence. Treat future ideas here as context.
