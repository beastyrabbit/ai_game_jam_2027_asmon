# Asmongold's AI Game Jam 2027: overview

> **Outdated in parts.** The site changed on 2027-01-01: at least 15 minutes of gameplay, a trailer of at most 60 seconds, Twitch optional, no separate login. Read [the rule changes](rule-changes-2027-01-01.md) first. They win over this page.

> Snapshot from 2026-12-31 of <https://joinaigamejam.com/>. The live site prevails. The organisers had not published the final entry terms at that point.
>
> Text is paraphrased. Short quotes mark places where the exact wording matters. "Inference" marks our own conclusions, and "from code" marks facts that appear in the site's JavaScript but not necessarily on a page.

See [schedule.md](schedule.md) for all dates and Berlin times.

## What it is

Source: `#/`, `#/faq`

- An online jam: build "the most fun game you can in 28 days".
- Prizes: $100,000 in cash plus 5,000 gifted subscriptions.
- Free to enter, solo or in a team of any size. One game per person.
- AI use is optional. Every AI tool used must be listed.
- Game-specific work may start on January 1, 2027 at 12:00 AM Central Time. Existing games are ineligible.
- The public votes on gameplay trailers and never downloads a game.

**Status at the snapshot:** entries and voting were not open. Only local browser drafts were possible, and a draft is not an entry. The public status endpoint reported the phase `upcoming` with the competition still pending, while Discord sign-in, Twitch linking and joining the Discord were available.

## Organisers and hosts

Source: `#/`, `#/faq`, `#/terms`

| Role | Named on the site |
|---|---|
| Host of the live finals | Asmongold |
| Organisers | Only "the organizers", with a "Jam Organizer" role in Discord. No company or person is named. |
| Judging panel | Members are not named. The draft terms say Asmongold may take part in judging. |
| Sponsors | None named in the files reviewed |

## Theme

Source: `#/faq`, `#/rules`

There is no set theme and no theme announcement. Theme, genre and engine are free to choose.

## Prizes

Source: `#/prizes`, `#/rules`

| Award | Prize | Decided by | Who can win |
|---|---:|---|---|
| 1st place | $50,000 | Community final vote | Finalists |
| 2nd place | $25,000 | Community final vote | Finalists |
| 3rd place | $15,000 | Community final vote | Finalists |
| Judges' choice | $10,000 | Judging panel | One finalist |
| Best creator game | 5,000 gifted subs | Judging panel | Any eligible creator entry, including games outside the top 30 |

- The cash awards add up to $100,000: $90,000 by community vote and $10,000 by the panel.
- One game can win several awards.
- The creator award needs a channel that can receive gifted subs and an active role in making the game. The draft terms give it no guaranteed cash value.
- There is no follower minimum for the cash awards, but every creator must link Twitch.
- Under the draft terms, a team prize goes to the verified representative or a designated entity, and the team splits it itself.

## Judging and voting

Source: `#/rules`, `#/games`, `#/faq`. Organiser-side details are from code.

| Stage | When (Central Time) | Who decides | How |
|---|---|---|---|
| 1. Review | Before an entry appears publicly | Organisers | They review the game, trailer and description. Edits trigger another review. |
| 2. Qualifying vote | January 29–31 | Eligible members of the jam Discord | Upvote or downvote on any number of trailers. A vote can be changed or removed (from code). |
| 3. Finalist selection | After qualifying | Vote ranking plus verification | The top 30 eligible games advance. |
| 4. Final vote | February 1, after the showcase | Eligible members of the jam Discord | A fresh ballot with up to three different finalists per voter. |
| 5. Panel awards | Around the finals | Judging panel | Judges' choice and creator award |

### Who can vote

- Voters need a Discord account created before December 1, 2026 at 12:00 AM Central, and membership of the jam server.
- Voters must be 18 or older, of legal age where they live, and accept the terms.
- Voters do not need Twitch, itch.io or an ID check.

### How finalists are chosen

- The ranking considers upvotes, downvotes and how many people rated the game. The formula is not published.
- Trailers appear in random order by default. Standings stay hidden until the final results are out.
- The person who submitted a finalist game must pass a private identity and age check. An invitation to verify can arrive during voting and does not guarantee a place.
- From code: a pending check keeps its rank, but organisers cannot publish the finalists until every required check is resolved. A lower-ranked game moves up only after a reviewed ineligibility decision.
- From code: the panel picks between games tied at the cutoff. If fewer than 30 games are eligible, all of them advance.

### How winners are chosen

- The three highest totals in the final vote win places 1 to 3. The panel breaks ties. Qualifying votes do not carry over.
- Judges' choice uses these weights:

| Criterion | Weight |
|---|---:|
| Fun and gameplay | 45% |
| Originality and creativity | 20% |
| Execution and polish | 15% |
| Replayability | 10% |
| Visual and audio presentation | 10% |

**What this means for a team (inference):** the trailer decides $90,000 of the $100,000, because both community rounds use trailers only. Judges' choice also requires reaching the top 30 first.

## Live finals, February 1, 2027

Source: `#/faq`, `#/rules`, `#/show`, `#/results`

1. Asmongold hosts the showcase.
2. Each finalist gets about five minutes for a trailer, a developer introduction, gameplay, commentary and panel feedback.
3. The final vote opens. From code: organisers are told to open it after the last finalist has been shown.
4. Results can be announced live once eligibility checks are complete, and then appear on `#/results`.

- `#/show` is a presentation tool for the broadcast, not a stream page. It lists finalists alphabetically and hides each winner until someone reveals it.
- From code: the tool lists the awards in the order creator, judges' choice, third, second, first.
- **Inference:** 30 finalists at about five minutes each is roughly 2.5 hours before the final vote opens.

## Links and channels

Source: site header and footer, `#/faq`, `#/safety`, `#/team`

| What | Where |
|---|---|
| Website | <https://joinaigamejam.com/> |
| Calendar file | <https://joinaigamejam.com/jam.ics> |
| Discord | Join through the "Join Discord" button on the site. No public invite link is shown. |
| Hashtag | `#asmongamejam` |
| Finals stream | No link given |

The channel links below work only for members of the jam server.

| Discord channel | Use |
|---|---|
| [#announcements](https://discord.com/channels/1587446251660644405/1587449292485042176) | Official updates |
| [#rules](https://discord.com/channels/1587446251660644405/1587449329726005269) | Official rules updates |
| [#submission-support](https://discord.com/channels/1587446251660644405/1587449947165429791) | Eligibility and rule questions |
| [#technical-support](https://discord.com/channels/1587446251660644405/1587449917448790068) | Site problems |
| [#looking-for-team](https://discord.com/channels/1587446251660644405/1587449497062080562) | Recruiting |
| [#work-in-progress](https://discord.com/channels/1587446251660644405/1587449735814586379) | Sharing footage |
| [#trailers](https://discord.com/channels/1587446251660644405/1587449766353047562) | Sharing trailers |
| [#trailer-discussion](https://discord.com/channels/1587446251660644405/1587449469492793474) | Discussing footage |
| [#safety](https://discord.com/channels/1587446251660644405/1587892877265207399) | Safety |
| `#programming` | Coding questions |
| `#report-an-issue` | How to report privately |

| Discord command | Use |
|---|---|
| `/verify` | Check your account |
| `/entry` | Check your entry (private reply) |
| `/status` | Current phase |
| `/staff` | Find the organisers |
| `/help` | Entry requirements, voting and reporting |
| `/safety` | Safety help |
| `/report` | Private report. Opens with the event. |
| `/ticket` | Follow up on a request |

## FAQ, condensed

Source: `#/faq`. The page showed 33 entries at the snapshot. Two of them depend on site settings and are marked "conditional".

### Status and dates

1. **Can I submit or vote yet?** (conditional) No. You can prepare a draft without signing in. It stays in your browser, and you must return to submit. Signing in or linking accounts does not enter you.
2. **When can I submit or vote?** Building starts January 1. Entries close January 28 at 11:59 PM Central. Voting is January 29–31 and the finals are February 1. `/status` shows the current phase.

### Starting and prior work

3. **I started last week. Can I enter that game?** No. Game-specific work must start on or after January 1, 2027 at 12:00 AM Central. Before that you may brainstorm broadly, learn tools, gather licensed assets and recruit. Design documents, prototypes and game-specific assets must wait.
4. **Can I reuse code, an engine or artwork?** Yes, if it is general-purpose and you have the rights. Disclose substantial reuse. Levels, characters, gameplay logic and menus for the entry must be new.
5. **Brainstorming, design docs or AI prompts?** Genre talk and broad ideas are fine beforehand. Detailed plans, implementation prompts, generated art or music, levels, code and prototypes are not, whether made by hand or with AI.
6. **Restart, sequel or remaster?** Continuing, polishing, reskinning or remastering older work is ineligible. A sequel must be a genuinely new game. A new title or a rewrite does not reset the start date. Ask about borderline cases in `#submission-support` first.
7. **How is the start date verified?** Keep dated snapshots, notes, exports or version history. Organisers may ask for them privately. An itch.io date and ownership code alone do not prove it.
8. **How do I prove I made the game?** After submitting, put the entry's verification code on the public listing. Development records may also be requested.

### Accounts and teams

9. **Which accounts do I need?** A Discord account created before December 1, 2026 at 12:00 AM Central. Voters need only that. Every creator links Twitch, and the submitter also authorises the itch.io account that owns the game. Everyone must be 18 or older and of legal age locally.
10. **Can I enter with a team?** Yes, of any size, with one game per person. The representative creates private team codes, and each teammate signs in, links Twitch and accepts the terms. The roster locks on first submission. Withdrawing does not free a slot.
11. **How do teams split a prize?** Agree in writing before entering. The draft terms pay the verified representative or a designated entity.
12. **Do I need an audience?** Not for the cash awards. The creator award needs a channel that can receive gifted subs and active participation in making the game.

### Tools and development

13. **Do I have to use AI or pay for it?** No. Free tools are fine, and you cover any costs. List every AI tool, use "Other" for unlisted ones, or "None".
14. **Can I livestream development?** Yes, it is optional. Keep secrets off screen, submit a separate gameplay trailer, and do not ask jam members to download or playtest.
15. **Is there a theme? What do judges score?** Any theme, genre and engine. The answer lists the weights shown above.

### Build and trailer

16. **Browser, multiplayer or online games?** Allowed if organisers can review a working Windows PC or browser game from the ZIP on itch.io. Explain servers and player requirements. A website or invitation alone is not enough.
17. **Hardware and VR?** Windows PC and browser are supported. State minimum specs. Ask before committing to a headset, special hardware, another platform or a particular GPU. No frame rate is specified.
18. **Demo now, sell later?** A demo must be a new, self-contained game with at least 30 minutes of gameplay, a beginning and an ending, and a free build throughout the event. You may sell the game afterwards.
19. **Can Steam replace itch.io?** No. A new public itch.io page dated January 1, 2027 or later is required. A Steam page is optional, and store links go only in the private entry form.
20. **Which file do I submit?** One free standalone ZIP as the only upload on the itch.io page. Limits: 512 MiB compressed, 2 GiB unpacked, 10,000 entries, 512 MiB per file. Stored or Deflate compression, with no passwords, nested archives or links. Do not change it after review.
21. **How long must the game and trailer be?** At least 30 minutes of gameplay. A YouTube or Vimeo trailer of at least 60 seconds with at least 30 seconds of unedited gameplay. No QR codes, download instructions, offsite directions or playtest requests.
22. **How does the automatic scan work?** (conditional) With your itch.io permission, the scanner downloads the ZIP, records its SHA-256, scans it and rechecks it periodically. Disconnecting suspends eligibility. Organisers still review builds separately.
23. **How do I share a trailer for feedback?** Post a jam entry link or a clean YouTube or Vimeo link on its own line in `#work-in-progress` or `#trailers`. No files, store pages, promotions or playtest requests, including by DM.

### Voting, verification and finals

24. **How does the vote work?** As described under "Judging and voting": trailers only, top 30, then up to three picks on a fresh ballot.
25. **How is manipulation handled?** Organisers can review unusual activity, void fraudulent votes and recount. Bots, alternate accounts, vote trades and paid votes are banned.
26. **Who must verify their identity?** The submitter of each of the 30 finalist games and other potential prize recipients, including for the creator award. Voters do not.
27. **What if I get a verification request?** Check "My entry" for the deadline and to ask for another method. Never send ID, selfies or payment details through Discord, email or tickets.
28. **What happens at the live finals?** As described under "Live finals".

### Safety, help and ownership

29. **Can I download games here?** No. Vote on trailers only. Approval does not guarantee that a file is safe.
30. **How do I report an unsafe entry?** Follow `#report-an-issue` in Discord. `/report` opens with the event. Give the entry title or link and never forward suspicious files.
31. **How do I check my entry in Discord?** Use `/entry` with the same account. The reply is private.
32. **Who gives official answers?** Organisers found through `/staff`, plus `#announcements` and `#rules`. Advice from other participants is unofficial.
33. **Who owns my game?** You do, and you can keep developing and selling it. Entering lets the organisers show and promote it as part of the event.

## Open questions

### Pending

- The final entry terms and privacy notice are not published.
- The site gives no date or time for entries to open.
- The start time of the finals is "TBA" in the calendar file.

### Contradictions and unclear wording

- **Live results:** the FAQ says results "can be" announced live once checks are complete. `#/results` says winners "will be" announced live on February 1.
- **Final vote basis:** the final vote is described as trailer-only, but it follows a showcase with gameplay, commentary and panel feedback.
- **"Verified voter":** `#/rules` uses this term for the final vote, while the FAQ says voters need no ID check. Inference: it means an eligible Discord account.
- **Who gets checked:** `#/prizes` says finalists must verify, the FAQ limits this to the submitter, and the draft terms say other team members may also be asked for evidence.
- **Finality:** from code, published results are called final. The draft terms still allow a prize to be forfeited and the next eligible entry to be selected.
- **Jam entry links for feedback:** the FAQ recommends them, but the trailer gallery opens only on January 29. Inference: use YouTube or Vimeo links before then.
- **Award name:** the creator award is called "Best creator game", "Best content creator game" and "Content creator award" in different places.

### Gaps

- Who sits on the judging panel, and does the panel play the games or only review material?
- How is the qualifying score calculated, and is there a minimum number of ratings?
- How long does the final vote stay open?
- Must developers appear live at the finals, in what form, and who plays the game?
- Where are the finals streamed?
- How long does entry review take, and does an entry still in review on January 29 lose voting time?
- How long do finalists get to complete verification?
- When does "throughout the event" end for keeping the game free and playable?
