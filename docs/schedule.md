# Asmongold's AI Game Jam 2027: schedule

> Snapshot from 2026-12-31 of <https://joinaigamejam.com/>. The live site prevails. The site calls these "planned dates", and the draft terms allow changes, suspension or cancellation.
>
> Text is paraphrased. "Inference" marks our own conclusions.

See [overview.md](overview.md) for prizes, voting and the FAQ.

## The three times that matter

| What | Central Time | Europe/Berlin |
|---|---|---|
| Building may start | Fri, January 1, 12:00 AM | **Fri, January 1, 07:00** |
| Entries close | Thu, January 28, 11:59 PM | **Fri, January 29, 06:59** |
| Live finals | Mon, February 1, time not announced | **Mon, February 1, possibly into February 2** (inference) |

Central Time is UTC-6 and Berlin is UTC+1 on all jam dates, so Berlin is 7 hours ahead.

## All dates and deadlines

Source: `#/schedule`, `#/faq`, `#/rules`, `#/terms`, `#/privacy`

The "Basis" column shows where the time comes from:

- **Text:** stated on a page.
- **Code:** a timestamp in the countdown (`home.js`), which holds `2027-01-01T06:00Z`, `2027-01-29T06:00Z` and `2027-02-01T06:00Z`.
- **Calendar:** the site's `jam.ics` file.

| Date and time as given (Central) | Europe/Berlin | Basis | Event | Consequence for a team |
|---|---|---|---|---|
| Before Dec 1, 2026, 12:00 AM | Before Dec 1, 2026, 07:00 | Text | Discord account cutoff | Every creator and voter needs a Discord account created before this. The creation date counts, not the date of joining the server. |
| Until Dec 31, 2026 | Until Jan 1, 07:00 | Text | Preparation | Broad ideas, learning tools, licensed general-purpose assets and recruiting are allowed. Design documents, project-specific prompts, prototypes and game assets are not. |
| Jan 1, 2027, 12:00 AM | Jan 1, 07:00 | Text, code, calendar | Building starts | Game-specific work may begin. Start dated evidence such as version history now. The itch.io page must be dated January 1 or later. |
| Not stated | Not stated | – | Entries open | Until then only local drafts are possible, and a draft is not an entry. Check `/status` in Discord. |
| 24 hours after creation, or the entry deadline if sooner | Same | Text | Team code expires | Each teammate must use their single-use code in time. |
| At first submission | Same | Text | Roster locks | Every teammate must be confirmed first. The listing address locks as well. |
| Jan 28, 11:59 PM | **Jan 29, 06:59** | Text, calendar | Entries close | Last moment to submit or edit. Afterwards only organisers can authorise critical fixes. |
| Jan 29, 12:00 AM | Jan 29, 07:00 | Code (text gives the date only) | Qualifying vote starts | Only approved entries appear in the gallery. Share the jam trailer page, never a build. |
| Jan 29 onwards, individual deadline | Individual | Text | Verification invitations | The submitter must watch "My entry". Missing the deadline can lead to disqualification after review. |
| Jan 31, end of day (code: Feb 1, 12:00 AM) | Feb 1, 07:00 | Code (text gives the date only) | Qualifying vote ends | The top 30 eligible games advance after verification. |
| Feb 1, time "TBA" | Feb 1, possibly into Feb 2 (inference) | Text, calendar | Live finals and final vote | Each finalist gets about five minutes. The final vote follows the showcase. |
| Feb 1, after the final vote | Feb 1 or 2 (inference) | Text | Results | Can be announced live once eligibility checks are complete. |
| Feb 8, 12:00 AM | Feb 8, 07:00 | Text | itch.io access ends | The jam's permission to recheck the build expires. Do not disconnect itch.io earlier, because that suspends eligibility. |
| End of the 14th calendar day after the prize notice | 07:00 the next morning | Text (draft terms) | Winner response deadline | Acknowledge the notice in "My entry" or risk losing the prize after review. |
| Within 60 calendar days after verification and paperwork | – | Text (draft terms) | Target for cash payment | A target, not a guarantee. |

## How "28 days" fits January 1 to February 1

- **January 1 to 28 is the build window.** From January 1, 12:00 AM to January 29, 12:00 AM Central is exactly 28 × 24 hours. The stated deadline of 11:59 PM is one minute earlier.
- **January 29 to 31 is the qualifying vote,** which takes three days.
- **February 1 is the finals day.**

"January 1 – February 1" therefore describes the whole event, and "28 days" describes only the time to build. The site does not explain this itself. The conclusion follows from its schedule and countdown timestamps.

## Planning notes for a team in Berlin

All points in this section are inference.

- The last full working day is Thursday, January 28. The deadline falls early on Friday morning.
- Submit well before the deadline. Entries need a scan and organiser approval before they appear, the site gives no review time, and voting starts right after the deadline.
- Avoid late edits, because each one triggers another scan and review.
- Keep the submitter reachable from January 29 to February 1. The site shows no gap between the end of voting and the finals day, and finalists cannot be published until their checks are resolved.
- Keep the evening of February 1 and the following night free in case the team reaches the finals.

## Open questions

### Pending

- **Finals start time:** "TBA" in the calendar file, and not mentioned on the pages.
- **Opening of entries:** no date or time is given. The countdown switches to "Drafts only" after January 1 if entries are still not enabled.
- **Final terms:** the 14-day and 60-day periods come from a draft.

### Contradictions and unclear points

- **Deadline:** the text says 11:59 PM, while the countdown and the end of the calendar entry point to 12:00 AM, one minute later. Treat 11:59 PM as binding.
- **Finals in the countdown:** it switches to "Live finals" at 12:00 AM Central on February 1. That is the end of voting, not a confirmed start time.
- **Voting hours:** the pages give only January 29–31, and the calendar lists all-day events. The exact hours come only from the countdown. The server controls the real phase, so the actual times may differ.

### Gaps

- How long is the final vote open?
- How long does entry review take?
- How much time do finalists get for verification between January 29 and February 1?
- How long must the game stay free and playable after February 1?
