# Submission portal reference

> **Outdated in parts.** The site changed on 2027-01-01: at least 15 minutes of gameplay, a trailer of at most 60 seconds, Twitch optional, no separate login. Read [the rule changes](rule-changes-2027-01-01.md) first. They win over this page.

Snapshot of [joinaigamejam.com](https://joinaigamejam.com/#/submit) taken on 2026-12-31. The site can change at any time, and the live site and organizer announcements prevail over this document.

This is a paraphrase, not the official rules. Each statement has one of two origins:

- **Stated** means the site tells entrants this. Anything without a label is stated.
- **Inferred** means it was read from the browser code. The page behaves this way, but no text promises it.

Server-side checks are not visible in the source. Passing every check in the form does not guarantee that the server or an organizer accepts the entry.

## Status on the snapshot date

- Entries and voting were not open. The form offered a local draft only.
- Discord sign-in, new Discord joins, Twitch linking and the itch.io connection were all reported as available.
- The site was set to its hosted scan mode, where the jam fetches the ZIP from itch.io itself. The code also contains an older mode in which the entrant picks the ZIP locally. This document describes the hosted mode, with a short note on the other one under [Build](#build-and-zip).
- Final entry terms and the final privacy notice were not published. Both pages are marked as drafts.

## Key dates

All event times are US Central Time. Central Standard Time is UTC-6 on every date below.

| Event | Central Time | UTC |
| --- | --- | --- |
| Discord account must be older than | December 1, 2026, 12:00 AM | December 1, 06:00 |
| Game-specific work may begin | January 1, 2027, 12:00 AM | January 1, 06:00 |
| Earliest itch.io page date | January 1, 2027 | |
| Entry and edit deadline | January 28, 2027, 11:59 PM | January 29, 05:59 |
| Qualifying vote | January 29 to 31, 2027 | |
| Live finals and final vote | February 1, 2027, time to be announced | |
| Jam's itch.io access ends | February 8, 2027, 12:00 AM | February 8, 06:00 |

## Accounts

| Account | Who needs it | Conditions |
| --- | --- | --- |
| Discord | Every creator, and every voter | Created before the cutoff above. Must be a member of the jam server. The account's creation date counts, not the date it joined. |
| Twitch | Every creator | Linked to the same person's Discord sign-in. No follower minimum for the cash prizes. |
| itch.io | Only the solo creator or team representative | Must be the account that owns the game page. |
| Steam | Nobody | A store page for the same game is optional and does not replace itch.io. |
| YouTube or Vimeo | Whoever hosts the trailer | The site does not ask you to link this account. |

Every entrant must be at least 18 and have reached the age of majority where they live.

### Joining

1. Choose **Join Discord** on the site. A Cloudflare security check runs first, then Discord asks for permission to add you to the server. Existing members use **Sign in** instead.
2. Sign in with Discord. If the site says you are not a member, join and then choose **Reconnect Discord**.
3. Link Twitch from the account menu or from **My entry**.
4. The representative links itch.io from **My entry**. The site offers this only after Discord and Twitch are both in place.

Signing in, linking accounts or saving a draft does not enter the competition.

### Keep the same accounts

- Each person uses one Discord and Twitch pair for the whole jam. After participation, only the original Twitch account can reconnect.
- After submission, only the original itch.io account can reconnect.
- Disconnecting itch.io suspends the entry's eligibility. Getting it back takes a fresh scan and another organizer review.
- The site session lasts one hour. Expect to sign in again during a long editing session.

### What the itch.io permission covers

The consent screen says itch.io grants more than access to the submitted game. It includes the public profile, project information including private projects and earnings, and downloads of games the account develops, games it owns, and free games. The jam says it uses the access only for the submitted game and keeps no data about unrelated projects or earnings. The grant ends when you disconnect or on February 8, 2027 at 12:00 AM Central.

If that is too broad for a personal account, decide which account will own the page before you publish it. The address and the itch.io account are both fixed after submission.

## Teams

- Teams can be any size. Each person may take part in one game only, and withdrawing does not free that slot.
- One representative submits, links itch.io, handles communication and is the default payee. Agree on roles and any prize split in writing beforehand.
- Names typed into the credits field do not register anyone. Each teammate must confirm personally.

### Adding a teammate

Team codes are available only while submissions are open.

1. The representative opens **My entry** and enters the game title and team name.
2. The representative creates one private code per teammate. The site shows each code once. It works for one person and expires after 24 hours or at the deadline, whichever comes first.
3. The teammate signs in with their own Discord, links their own Twitch, opens **My entry** and chooses **Join with a team code**.
4. The teammate checks the title and team, confirms age, accepts the rules and terms, and joins. This uses their one entry.
5. The representative refreshes the team and cancels every unused code.

### Team states

| State shown | Meaning | What to do |
| --- | --- | --- |
| Confirmed | The teammate has accepted. | Nothing. |
| Awaiting teammate | The code is unused. | Have the teammate use it, or cancel it. |
| Code expired | The code ran out. | Cancel it and create a new one. |
| Reconnect original Twitch account | The teammate's Twitch link is missing. | The same Twitch account must reconnect. |
| Review updated terms | The terms changed after they accepted. | The teammate must accept again. |

### Team limits to plan for

- The title and team name stay fixed while anyone is invited or confirmed. Settle both before creating the first code.
- Teammates can leave or be removed only before the first submission. The first submission locks the roster.
- **Inferred:** for a team, the title and team name remain read-only after submission too, because the roster stays confirmed.
- **Inferred:** the form also requires every seat to be **Confirmed** when you send an update. One teammate who unlinks Twitch or has not accepted new terms can block a revision.

## Entry form

The form has four steps: Game details, Links & media, Team & credits, and Review. "Limit" is the maximum number of characters unless noted.

### Game details

| Field | Required | Limit and format |
| --- | --- | --- |
| Game title | Yes | 100 |
| Developer or team name | Yes | 100 |
| Genre | Yes | Pick one of 107 listed genres, or **Other** and type your own, up to 50. The custom value cannot be "other". |
| Estimated playtime in minutes | Yes | Digits only, whole minutes, 30 to 100,000 |
| Tags | No | Up to 8, comma-separated, 32 characters each, 270 for the whole field |
| Game description | Yes | 3,000. Public. |
| Instructions and controls | Yes | 2,000. Include setup, controls and the goal. Organizers only. |

### Links & media

URL fields allow up to 1,000 characters.

| Field | Required | Format |
| --- | --- | --- |
| itch.io game page | Yes | The individual public game page. Locks on submission. |
| Steam store page | No | `https://store.steampowered.com/app/<number>` for the same game. Locks once submitted. |
| Gameplay trailer | Yes | A public YouTube or Vimeo video without tracking parameters |
| Detected trailer length in seconds | Yes | Read-only. Filled in by playing the preview. At least 60. |
| Unedited gameplay in seconds | Yes | Whole seconds, at least 30, no more than the trailer length |
| Cover image | With a Vimeo trailer | PNG, JPG or WebP up to 2 MB, from itch.io or the linked Steam game. Leave it blank to use the YouTube thumbnail. |
| Creator channel | For the creator award only | Full HTTPS URL of your linked Twitch channel or your YouTube channel |

### Team & credits

| Field | Required | Limit and format |
| --- | --- | --- |
| Private creator credits | Yes | 1,500. List everyone who worked on the game. Solo creators list themselves. |
| AI tools used | Yes | Select every tool the whole team used, or **None**. **None** cannot be combined with other choices. |
| Other tool names | If **Other** is selected | 200, comma-separated. "None", "n/a" and "other" are not accepted. |
| Asset credits and AI details | Yes | 1,500. Explain AI use, credit third-party assets and licenses by name, and list substantial reuse. Write "None" if nothing applies. Public. |
| Private contact | Yes | 200. An email address or Discord handle. Organizers only. |

The AI tool choices are:

- **Code, writing and planning.** ChatGPT, Codex, Claude, Claude Code, Gemini, Copilot, GitHub Copilot, Meta AI, Cursor, Windsurf, Grok, DeepSeek, Qwen, Mistral, Replit Agent, Lovable, Bolt, v0.
- **Images and 3D.** Midjourney, DALL·E, Stable Diffusion, FLUX, Nano Banana, Seedream, Soul, Adobe Firefly, Ideogram, Leonardo AI, Meshy, Tripo, Hunyuan3D.
- **Video and animation.** Higgsfield, Kling, Runway, Sora, Veo, Seedance, Luma, Pika.
- **Music, sound and voice.** ElevenLabs, Suno, Udio, Stable Audio.

### Confirmations at the Review step

All six are required:

1. The roster is complete, and every creator in it has confirmed. You understand that it locks.
2. You own the game, can prove control of the listing, and started development on or after January 1, 2027. You authorize the jam to download, scan and periodically recheck the ZIP.
3. You hold the necessary rights. The game is free, playable and suitable for livestreaming, with no malware, credential collection or hidden downloads. You will follow the safety rules.
4. As representative, you will complete private identity, age and eligibility checks by the given deadline if selected.
5. You are at least 18 and of legal age where you live.
6. You agree to the competition rules and event terms.

A Cloudflare security check runs when you submit.

### Links in text fields

Text fields must not contain links. Only the URL fields may.

**Inferred:** the check looks for anything shaped like a domain, so it also rejects harmless text. These forms trigger it:

| Rejected | Write instead |
| --- | --- |
| `three.js`, `node.js`, `asp.net` | Three JS, Node JS, ASP NET |
| A tool or site name that includes its domain | The product name alone |
| A missing space after a full stop, as in `goal.Then` | `goal. Then` |
| Source file names such as `main.py` | The name without its extension |
| IP addresses and four-part version numbers | Up to three parts, such as `1.2.3` |
| A Discord handle that contains a dot | A plain email address |

The private contact field accepts an email address only when it is the entire value. An email followed by other text is rejected.

### What is public

Public entries show the title, developer or team name, genre, tags, description, cover, trailer, and the AI and asset disclosures. The site keeps store and channel links, credits, controls, ZIP details, contact and review notes off public pages. The itch.io page itself remains public on itch.io.

## itch.io page

- Publish a new, public game page dated January 1, 2027 or later. An earlier page does not qualify, and the page date alone does not prove when work began.
- Keep the game free throughout the event, with no purchase or paid subscription.
- Host exactly one upload, the review ZIP. Do not add other files or external download links.
- The representative must be able to authorize the itch.io account that owns the page.
- After submission, add the verification code from **My entry** to the public game description. Leave it there until organizers have verified ownership.

**Inferred** URL rules:

- The form expects `https://<account>.itch.io/<game>` with no query string, fragment or extra path. A custom domain does not pass.
- Some generic addresses are refused because they match itch.io functions, for example `play`, `download`, `games`, `jam` or `bundle`. Use the game's real name.
- Do not rename the page address after submitting.

## Steam page

The Steam page is optional and is only for organizer review. It must be for the same game. **Inferred:** a page left out of the first submission can still be added in a later edit, but one already submitted cannot be changed.

## Trailer

- Host it on YouTube or Vimeo, publicly viewable without signing in, with embedding allowed.
- Make it at least 60 seconds long, with at least 30 seconds of unedited gameplay.
- Keep download links, QR codes, offsite instructions and requests to message you for a build out of the video, its description, thumbnail, overlays and end cards. That rules out putting the itch.io or Steam link in the video description.
- Voters judge the trailer alone in both rounds. They are told never to download a game.

Paste one of these forms:

```text
https://www.youtube.com/watch?v=VIDEO_ID
https://vimeo.com/VIDEO_NUMBER
```

The Safety page has a tool that strips sharing parameters.

**Inferred** behaviour:

- The length is rounded down to whole seconds, so a trailer of 59.9 seconds fails. Leave a few seconds of margin.
- The length detector ignores YouTube videos flagged as live content. Upload a normal video instead of using a stream recording.
- Vimeo links with a private hash after the number do not pass.
- Changing the trailer URL clears the detected length. Play the preview again.

## Cover image

- With YouTube, leaving the field blank uses the video thumbnail.
- With Vimeo, a cover is required.
- No QR codes, external links or download instructions in the artwork.

**Inferred:** the form accepts only a direct image address. For itch.io this is an `img.itch.zone` address ending in `.png`, `.jpg`, `.jpeg` or `.webp`. For Steam it is a standard header, capsule or library image of the linked app. A YouTube thumbnail must belong to the submitted trailer. Links to a page, or to any other image host, fail. The form does not check the 2 MB limit, so check it yourself.

## Build and ZIP

The game must be a working Windows PC or browser game with at least 30 minutes of gameplay and a clear beginning and ending. For VR, special hardware, another platform or a particular GPU, ask the organizers first. List minimum specs and setup needs.

| Limit | Value |
| --- | --- |
| Compressed ZIP | 512 MiB |
| Unpacked size | 2 GiB |
| Files in the archive | 10,000 entries |
| Largest single file | 512 MiB |
| Compression | Stored or Deflate |
| Not allowed | Passwords, nested archives, links |

- The ZIP must be standalone. A browser game must include its playable export. An external website or an invitation cannot replace it.
- For online games, explain server setup, availability and player requirements. Do this in words, because the text fields reject web addresses and IP addresses.
- The entry form mentions only the 512 MiB limit. The other limits are on the Rules page and in the FAQ.

### Fingerprint and scans

You do not upload the ZIP to the jam site or calculate a hash. When you submit, the jam records the file details from itch.io. The first scan calculates the SHA-256, and later downloads are compared with it. Rechecks continue during the event.

Leave the ZIP unchanged after submitting. Replacing or re-uploading it needs a new submission, scan and review. A clean scan does not approve the entry, because an organizer still has to review it.

**Alternate mode.** If the form shows a **Choose ZIP** button, the site has switched to local selection. You then pick the exact ZIP that is on itch.io, and the browser calculates its size and SHA-256 without uploading it. You must choose it again after every edit or resumed draft.

### Scan states in My entry

| State | Meaning | Action |
| --- | --- | --- |
| Awaiting scan | No current result for this revision. | Wait. |
| Queued for scan, Recheck queued | The scanner will pick it up automatically. | Wait. |
| Scanning ZIP, Rechecking ZIP | A scan is running. | Wait. |
| Retry scheduled | The last attempt could not finish. | Wait. Check that the page and ZIP are still available. |
| Scan current | The latest scan was clean. | Wait for organizer approval if still pending. |
| Recheck due | A new clean scan is needed before approval or restoration. | Wait. |
| Check required | A possible threat, a ZIP that could not be cleared, or a ZIP that does not match the submission. An organizer must review it. | Read the message and any note. Contact the organizers if it is unclear. |
| Scan hold | The entry is held. A clean recheck and an organizer's release are both needed. | Do not swap files blindly. Contact the organizers. |
| Review closed | The entry is no longer awaiting approval. | Read the organizer's note. |

## Entry states

| State | Meaning |
| --- | --- |
| Local draft | Saved in this browser only. Not an entry. |
| pending | Submitted and waiting for review. The verification code appears in this state. |
| approved | Accepted by an organizer. It can appear in the public gallery when voting opens. |
| rejected | Declined. Read the organizer's note. |
| on hold | Hidden from public view until an organizer resolves the concern. |

**Inferred:** the **Edit entry** button appears for any submitted entry while submissions are open, so a rejected entry can apparently be corrected and sent again before the deadline.

Members can also check their entry privately with `/entry` in the jam Discord.

## Drafts

- Drafts live in the browser's local storage. They do not sync between devices or teammates.
- A draft leaves out the private contact and the confirmations. **Inferred:** it also leaves out the detected trailer length, so play the trailer again after resuming.
- Linking itch.io leaves the page. Re-enter the private contact afterwards.
- Anyone using the same browser profile may be able to read the draft.
- Keep the master copy of all form text in a shared team document.

## What can change, and when

| Item | Before first submission | After submission, before the deadline | After the deadline |
| --- | --- | --- | --- |
| Roster | Yes | Locked | Locked |
| Title and team name | Yes, unless someone is invited or confirmed | Solo yes. Team no (inferred). | No |
| itch.io address | Yes | Locked | Locked |
| Steam address | Yes | Locked if already submitted | Locked |
| Other form fields | Yes | Yes, with a new review | No |
| ZIP | Yes | Yes, with a new submission, scan and review | No |
| Switching to a different game | Yes | No | No |

After the deadline, only organizers can authorize critical fixes. Every edit sends the entry back for review, including an approved one. The site gives no review turnaround time, so avoid cosmetic edits close to the deadline.

## Identity and prize checks

These apply to the submitting representative of each finalist and to any other potential prize recipient, including the creator award.

- An invitation can arrive during voting. It does not confirm a rank, a finals place or a prize.
- Check **My entry** for the status and the private deadline. A third party may ask for a government-issued ID, proof of age or residence, and a selfie.
- You can request an alternative review in **My entry**. This does not move the deadline.
- Winners have a separate period of 14 calendar days to respond to the prize notice. Acknowledge it in **My entry**.
- Never send ID, selfies, tax forms or payment details through the jam site, Discord, email or tickets. Confirm any outside request with the organizers first.

| State | Meaning |
| --- | --- |
| Verification requested | Complete the check before the deadline. |
| Alternative requested | Organizers have your request. The original deadline still applies unless they extend it. |
| New attempt requested | Another attempt is needed. |
| Overdue, review needed | The deadline passed. Organizers review the case before deciding. |
| Verified | Checks are complete. |
| Ineligible | A reason is shown. You can ask for a review. |

## Common errors

Messages are shortened.

| Message or symptom | Cause | Fix |
| --- | --- | --- |
| Remove links from this field | Something in the text looks like a domain | See [Links in text fields](#links-in-text-fields). |
| Use your individual itch.io game page | Query string, extra path, custom domain, generic address or download link | Paste the plain page address. |
| Use a public YouTube or Vimeo video URL | Tracking parameters, a playlist or an unsupported form | Use the Safety page's link tool. |
| No duration received yet | The video was not played, embedding is off or something is blocking the player | Play it, allow embedding, then choose **Reload trailer**. |
| Enter at least 60 whole seconds | The trailer is too short | Upload a longer trailer. |
| Unedited gameplay cannot exceed the full trailer length | The gameplay value is too high | Enter the real number of seconds. |
| Use an itch.io cover | Wrong image host, or an image from another video or app | Use a direct image address as described above. |
| Add a cover for a Vimeo trailer | Vimeo has no automatic thumbnail here | Add a cover. |
| Use the Twitch account linked to your jam profile | The creator channel is not the submitter's linked Twitch | Use the submitter's channel or a YouTube channel. |
| Enter whole minutes using digits only | Text such as "30 min" or "~45" | Enter `45`. |
| Refresh your team | An unused code or an unconfirmed teammate | Cancel codes and resolve every seat. |
| Verification failed to load | A blocker stops Cloudflare's check | Allow `challenges.cloudflare.com` and retry. |
| Could not confirm this change | The connection failed during a save | Open **My entry** and check the saved state before sending again. |
| **Reconnect Discord** link beside an error | The session ended | Reconnect, then re-enter the contact and confirmations. |
| **Refresh page** link beside an error | The saved entry or team changed elsewhere | Reload before editing. |
| itch.io authorization is pending | The jam's itch.io connection is unavailable | Keep the draft and watch the announcements. |

## Submission checklist

### Before January 1

- [ ] Every creator is 18 or older and of legal age where they live.
- [ ] Every creator has a Discord account created before December 1, 2026, 12:00 AM Central.
- [ ] Every creator has joined the jam Discord through the site and linked their own Twitch.
- [ ] No creator is on another entry.
- [ ] The team has chosen its representative and the itch.io account that will own the page.
- [ ] If you want the creator award with a Twitch channel, that channel belongs to the representative.
- [ ] Roles, credits and the prize split are agreed in writing.
- [ ] No game-specific design, prompts, code or assets exist yet.

### From January 1, 12:00 AM Central

- [ ] Version control has been running since the first day.
- [ ] A shared log tracks AI tools, third-party assets, licenses and reused code.
- [ ] The final entry terms and privacy notice have been published, and everyone has read them.
- [ ] The new itch.io page is published with a final address.
- [ ] The title and team name are final.

### Once submissions open

- [ ] The representative has linked itch.io.
- [ ] Each teammate has joined with their own code and shows as **Confirmed**.
- [ ] Unused and expired codes are canceled.

### Build and page

- [ ] The game has at least 30 minutes of play, with a beginning and an ending.
- [ ] The ZIP is within every limit in the build table and contains no nested archives.
- [ ] The ZIP downloaded from itch.io runs on a clean Windows PC or in a browser.
- [ ] The ZIP is the only upload, and the game is public and free.
- [ ] The page has no external download links.

### Trailer and cover

- [ ] The trailer is over 60 seconds, with at least 30 seconds of unedited gameplay.
- [ ] The video is public, embeddable and plays without signing in.
- [ ] The video, description, thumbnail and end cards have no links, QR codes or download directions.
- [ ] The cover is set, or a YouTube thumbnail will be used.

### Submit, well before January 28

- [ ] All text fields are free of anything shaped like a link.
- [ ] The trailer has been played in the form, and its length was detected.
- [ ] The private contact is a plain email address or a handle without dots.
- [ ] All six confirmations are true and checked.
- [ ] **My entry** shows the submitted game as **pending**.
- [ ] The verification code is saved and added to the itch.io description.

### Until the deadline

- [ ] The scan state is **Scan current**.
- [ ] Organizer notes have been answered.
- [ ] Any edit was sent before January 28, 11:59 PM Central (January 29, 05:59 UTC), with time left for review.
- [ ] The entry shows **approved**.

### After the deadline

- [ ] Nobody changes the ZIP, the page address, the price or the visibility.
- [ ] Nobody unlinks Twitch or itch.io, or leaves the jam Discord.
- [ ] The representative checks **My entry** daily from January 29 for verification requests.
- [ ] A winner acknowledges the prize notice within 14 calendar days.

## Open questions

Ask in `#submission-support` where the answer affects your plan.

### Contradictions and unclear wording

1. **Terms.** Submitting requires agreement to the event terms, and the Rules page refers to final terms. Only a draft summary exists.
2. **Deadline minute.** The text says 11:59 PM Central. The countdown and the end of the calendar entry point to 12:00 AM. Treat 11:59 PM as the limit.
3. **Editing until the deadline.** The Rules page says entries can be updated until then. The form keeps the title and team name fixed for teams, and store addresses are locked.
4. **Keeping the ZIP unchanged.** The site says to leave the submitted ZIP alone, and also allows a new build with a new scan and review. The safest order for swapping the file and updating the entry is not explained.
5. **Cover image.** The form labels it optional but requires it with Vimeo.
6. **Creator channel format.** The placeholder shows addresses without `https://`. The help text and the check need the full HTTPS URL.
7. **Server details.** The FAQ asks online games to explain server setup. The form rejects web addresses and IP addresses in the instructions field.
8. **Contact format.** The field invites a Discord handle, but the link check rejects handles that contain a dot.
9. **YouTube live links.** The form accepts the address format, but the length detector ignores videos flagged as live content.

### Gaps

1. When exactly will submissions and team codes open?
2. How long does review take, and what happens to an entry still pending when voting starts?
3. Is an unlisted trailer acceptable? The text says public, and the form cannot tell the difference before playback.
4. May an itch.io draft page be created before January 1 if it is published afterwards?
5. For a browser game, may the single ZIP be set to play in the browser on itch.io, or must it also be offered as a download?
6. Are optional donations on a free itch.io page allowed?
7. Do engine files that are ZIP archives under another extension count as nested archives?
8. Can a creator award entry use the Twitch channel of a teammate who is not the representative? The form accepts only the submitter's.
9. Does the verification code change after a revision, and must it stay on the page after approval?
10. How does a team withdraw? The rules mention withdrawal, but the portal code reviewed has no control for it.
11. How long must the page, the ZIP and the itch.io link stay in place after the finals?
12. What qualifies as a critical fix after the deadline?
