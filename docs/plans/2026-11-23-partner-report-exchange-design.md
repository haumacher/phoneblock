# Partner report exchange (Nize) — design

Date: 2026-11-23

## Problem

A partner service (Nize, caller-ID app) offers to exchange spam reports mutually. Their feed
(`GET /api/v1/external/comments?from=<ms>&to=<ms>`) contains only reports made directly by their
own users, never imported data, so neither side echoes the other's data back. PhoneBlock must offer
the same: an incremental feed of its own users' reports, without imported votes.

PhoneBlock's vote counters (`NUMBERS.VOTES`, the EMA evidence columns, the rating tallies) add up all
sources, so the feed cannot be derived from them.

## Key observation

Every vote a PhoneBlock user casts already leaves a per-user row:

| Path | Per-user trace |
|---|---|
| web rating, `POST /api/rate` (mobile app, dongle), settings blacklist | `PERSONALIZATION` + `COMMENTS` (USERID, RATING, COMMENT) |
| Fritz!Box CardDAV block | `PERSONALIZATION` |

Imports never write `PERSONALIZATION`: meta search writes `COMMENTS` with `SERVICE` set and no
`USERID`, the FTC import writes only vote counters.

So **an exported report is a blocked `PERSONALIZATION` entry**, enriched from the user's
`COMMENTS` row — imports are excluded by construction and the vote aggregation stays untouched.
Since #863 the feed reads its own ledger `FEED_REPORTS`, maintained wherever such an entry is
written (see *Export ledger* below), so that removed blocks and edits can be reported.

Out of scope: anonymous (captcha) web ratings — no user, no stable sender id.

## Privacy rule

Only spam reports are exchanged. Legitimate ("trustworthy") reports are neither exported nor
imported, and imported reports that are not counted are not stored either.

## Export

`GET /api/partner/reports?from=<ms>&to=<ms>` (bearer token with a dedicated partner access right,
not obtainable through the normal settings UI).

- Window clamped to `[today 00:00 UTC − 10 days, today 00:00 UTC]`, default the previous full
  UTC day; reports become visible the day after they are made.
- Source: the export ledger `FEED_REPORTS` (one row per exact block of a user, see below),
  windowed on the time of the last change (`CHANGED`); active reports only for numbers with at
  least 2 votes (see below), left-joined with the newest `COMMENTS` row on (USERID, PHONE).
  `created` = `CHANGED`, sorted by `created` ascending, a deletion before a report at the same time.
- `includeDeleted=true` adds the deletions of delivered reports (without the vote filter). Without
  it, the feed contains active reports only.
- Corroboration filter: a report is exported only if its number has at least
  `PartnerExport.MIN_VOTES = 2` votes in `NUMBERS.VOTES` (all sources, including imported votes)
  at feed-generation time; a number without a `NUMBERS` row is never exported. A user's single
  test block (e.g. of the own number to try the filter) must not leave PhoneBlock. The filter is evaluated when the feed is requested; a report whose
  number has fewer than 2 votes at that time is simply not delivered (accepted, no promise that it
  shows up later).
- Response, same shape as the partner's feed:
  `{"comments": [{"id", "phone", "senderId", "created", "text", "score", "typeId", "deleted"}]}`
  - `phone`: E.164 (`+49…`)
  - `senderId`: HMAC-SHA256(secret, userId), hex, truncated to 32 chars — not a plain hash, user
    ids are sequential and would be trivially reversible
  - `id`: HMAC-SHA256(secret, userId | phone), same format — identifies the pair (user, phone):
    an edit, a deletion and a block again carry the same `id`
  - `score`: always 1
  - `typeId`: from the rating (table below); `text` only when the comment is non-blank; no `name`
  - a deletion carries only `id`, `phone`, `senderId`, `created` (time of the deletion) and
    `"deleted": true`

### Export ledger (#863)

`FEED_REPORTS` (USERID, PHONE, CHANGED, DELETED, DELIVERED), one row per (user, phone):

- **Number blocked** (`BlockList.addPersonalization()`, used by web/API ratings, the settings
  blacklist, CardDAV and the auto-added block of an intercepted call): create the row, or set it
  back to a report with the current time. No rows for wildcards and whitelist entries.
- **Category or comment edited** (`SpamReports.addComment()` with a user,
  `updateUserComment()`, `updateUserRating()` when the value changes): set the current time on an
  active report, so it is sent again.
- **Block removed, moved to the whitelist** (`BlockList.removePersonalization()`) **or account
  deleted** (`DB.deleteUser()`): a delivered report becomes a deletion with the current time, an
  undelivered one is removed (the partner never hears about a short test).
- **Feed request:** the active reports of a response are marked delivered after the response was
  written successfully.
- **Cleanup:** a daily task removes deletions older than the feed window. Delivered reports stay as
  long as the block exists, so a later removal can still be reported.

The hooks are default methods of the MyBatis mappers (the plain statements are not to be called
directly), so no write path can miss the ledger. Imports never write a personal block or a comment
with a user, so they never create a row. `DELIVERED` refers to the one partner there is.

## Import

Daily scheduled task (like the FTC import), polling the partner's previous full UTC day (and on
catch-up, the days since the last successful run, at most 10), with `includeDeleted=true`.

Classification of a partner report, rules in order:

1. `typeId == 2` (trustworthy) → skip
2. `score >= 3` → skip
3. `score` is 1 or 2 → import; category from `typeId`, missing or Unknown (1) → `B_MISSED`
4. no `score` and `typeId` in 3..11 → import with that category
5. anything else → skip

An imported report:

- is recorded in the ledger `EXTERNAL_REPORTS` (SOURCE, ID, PHONE, SENDER, CREATED, RATING);
  an existing (SOURCE, ID) with the same or a newer `created` means it was already imported →
  skip (overlapping or repeated windows are harmless),
- counts as one full vote at its `created` time (`processVotes` + rating tally), like every
  FTC complaint and every meta-search comment — decay handles aging, no per-sender refresh logic,
- creates a `COMMENTS` row (`SERVICE = 'nize'`, ID = partner id, no USERID) **only when its text
  is non-blank**,
- never touches `PERSONALIZATION`, so it can never reappear in our export.

Deleted and edited reports (#863): the partner's `id` identifies the pair (reporter, phone).

- **Deletion** (`"deleted": true`) of a known `id` with a newer `created`: take back the counted
  report — vote, rating counter, the remaining spam evidence and the comment (its ID is the
  partner's `id`) — and remove the ledger row. Unknown `id`s are ignored.
- **Edit** (known `id`, newer `created`): take back the old report with the rating from the
  ledger, then process the new one like a first report. If it is no longer spam, it just stays
  removed.
- The reversal uses the same calculation as for a user's own entry
  (`DB.revertPersonalContribution()`), so only the part that has not decayed yet is subtracted.

The ledger keeps `SENDER` for later analysis (e.g. a per-sender cap) and allows reverting a
source's votes should the exchange end.

## Category mapping

| PhoneBlock rating | export typeId | partner typeId | import rating |
|---|---|---|---|
| B_MISSED | 1 Unknown | 1 Unknown | B_MISSED |
| C_PING | 10 Ping calls | 10 Ping calls | C_PING |
| D_POLL | 6 Survey | 6 Survey | D_POLL |
| E_ADVERTISING | 5 Aggressive advertising | 5, 9 | E_ADVERTISING |
| F_GAMBLE | 3 Sweepstakes | 3 Sweepstakes | F_GAMBLE |
| G_FRAUD | 8 Cost trap | 4, 7, 8 | G_FRAUD |
| — | — | 11 SMS spam | B_MISSED |
| A_LEGITIMATE | never exported | 2 | never imported |

A blacklist entry without a `COMMENTS` row exports as typeId 1.

## Configuration (JNDI)

- `exchange/secret` — HMAC secret for `id`/`senderId` (export disabled without it)
- `nize/enabled`, `nize/url`, `nize/token`, `nize/schedule/hour`, `nize/schedule/minute`
