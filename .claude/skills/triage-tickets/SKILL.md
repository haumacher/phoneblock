---
name: triage-tickets
description: Go through the open GitHub issues with the user, newest first and one at a time — ground each request in the code, present a short plan or a suggestion to close, discuss it until it is agreed, then post the plan to the issue and label it ready-for-impl. Plans only, never implements; implement-tickets works off the result. Use when the user says "triage the tickets", "go through the open issues", "make tickets ready for implementation" or similar.
---

# Triage the open tickets

Turns open issues into decisions: a plan agreed with the owner and labeled `ready-for-impl`, a
closed issue, a question to the reporter, or a deliberate postponement. The counterpart is
**`implement-tickets`**, usually running in another session at the same time.

**Do not implement anything here**, however small. No branches, no PRs, no edits in the repo.

## 1. Intake

```bash
gh issue list -R haumacher/phoneblock --state open --limit 200 --json number,title,labels,author,updatedAt
gh pr list -R haumacher/phoneblock --state open --limit 100 --json number,title,body,closingIssuesReferences
gh issue view <n> -R haumacher/phoneblock --json title,body,author,comments \
  --jq '"# "+.title+" ("+.author.login+")\n"+.body+([.comments[]|"\n--- "+.author.login+":\n"+.body]|join("\n"))'
```

`gh issue view --comments` fails with a Projects-classic GraphQL error; use the `--json` form.

- **Skip** issues with an open PR (also when the PR only mentions the number) and issues already
  labeled `ready-for-impl` or `postponed`. Don't list the skipped ones to the user.
- **Order:** newest first. The user's "continue" means the next one. New issues arrive while you
  work: rerun the query now and then and take a newer one first.

## 2. Ground the request in the code

Read the **whole thread**: the owner may already have decided something there, and a contributor
may have offered to do the work. Then check against current code:

- `git fetch origin` and read `origin/master` (`git show`, `git grep <pattern> origin/master`, or
  a detached worktree in the scratchpad). The checked-out branch may belong to another session;
  don't switch or change it.
- Find out what happens **today**, where the change would go, and what gets in its way. Often the
  request is already implemented, has been released, or its reason is gone.
- Don't guess at what can be checked: try it or measure it. If only
  production data answers the question, give the user **one short query** and say what its result
  decides.

## 3. Present one ticket

One ticket per message (§6 has the exception), short enough to read in a minute. The first attempt
at this, an overview of all 62 tickets at once, was "much too much to read".

```markdown
## #<n>: <what it is about, in plain words>

**Request:** who wants what, and why. Say "your ticket" if the owner opened it.

**Today:** what the code does now; the cause, for a bug.

**Plan**
1. <behavior, one point per line>

**To decide:** the open question, with your recommendation.
```

- Describe behavior, not code. Files and pitfalls go into the issue (§5), not the chat.
- Recommend one solution. Name an alternative only if the user really has a choice to make.
- Prefer the smallest plan that meets the request: reuse an existing path, no new setting, no
  trial mode, no extra table or role unless it is needed. If you think a requirement is missing
  that nobody stated, **ask** about it; don't put it into the plan.
- If the request isn't worth it, say so and suggest closing it or a cheaper variant.

## 4. Discuss until it is agreed

- **A question from the user means the plan is not agreed**, even if the same message settles
  other points ("do both. Why do they need extra RAM?"). Answer the question and wait. Don't
  post, don't label: another session may start on the issue within minutes.
- After a change of direction, present the revised plan and ask again. If the user corrects a
  point and clearly approves the rest, take the correction over and post.
- If you labeled too early, remove the label at once and say so.
- If you find that something you said earlier was wrong, correct it in the next message.

## 5. Post the plan and label it

Only now write to GitHub. Post **one** comment in the issue's language, headed
`## Implementation plan` (German: `## Implementierungsplan`); `implement-tickets` looks for it:

```markdown
## Implementation plan

**Base branch:** `master` (server | dongle | mobile). Prerequisites: "Start after #<m>".

**Goal:** one sentence.

**Today:** the facts the implementer needs.

### Behavior
1. The agreed points. Decisions of the owner as "Decided: …".

### Where
- Files, existing code to reuse, pitfalls you found; translations; release notes of the
  upcoming version.

### Tests
- The cases that matter, including the edge cases.

### Out of scope
- What was rejected or left out in the discussion.
```

```bash
gh issue comment <n> -R haumacher/phoneblock --body-file <file>
gh issue edit <n> -R haumacher/phoneblock --add-label ready-for-impl
```

- The plan must stand on its own: the implementing session doesn't know this conversation.
- **Base branch** is where the change ships, following the branch rules in `CLAUDE.md`.
- **Prerequisites:** name issues that must be done first, including those that change the same
  file. If one only counts once it is deployed, say so ("available on pb-test").
- **Acceptance gate:** if the user wants to test before the merge, write "Test on pb-test before
  merging". Likewise for paid steps that need an approval first.
- If the plan changes later, **edit this comment**, so there is only one valid version. If the
  issue is already being implemented, tell the user instead.
- Add missing component and kind labels (`server`, `dongle`, `pb-mobile`, …; `bug`, `enhancement`, …).
- Tell the user about any detail you added while writing that wasn't discussed.
- Issues are public: no production data about persons, no tokens, no real phone numbers or email
  addresses.

Then report in one line, with the link to the comment, and present the next ticket in the same
message.

## 6. Other outcomes

| Outcome | What to do |
|---|---|
| **Done, answered or obsolete** | Suggest closing with a short comment. Several clear cases can go into one message as a list with one reason each; the user approves the list. |
| **Not wanted** | Close with `--reason "not planned"`; add the label `wontfix` if the user says so. |
| **Reporter must answer first** | Suggest the question to the user. Only once they agree, post it (with the plan so far if it helps) and label the issue `feedback-required`, not `ready-for-impl`. |
| **A contributor is on it** | Don't label it, or the work is done twice. Suggest answers to their open questions. |
| **Postponed or skipped, or the user handles it** | Leave it open without `ready-for-impl` and label it `postponed`, so later runs skip it. The user removes the label to bring it back. Comment only if the user wants one or there is a new finding. |
| **Needs work elsewhere first, or a follow-up** | After approval, create a new issue with the plan in it, label it, and refer to it from the first one. |

Close only what the user approved, and nothing that merely resembles it. An issue that is merged
but not yet released gets `release-pending` (see `implement-tickets` §6).

## 7. Wrap up

When the list is done or the user stops, report briefly: how many issues are open now and at the
start, which are ready, who each waiting issue waits for, what is postponed, and what only the
user can do (an upload, a setting on the server). Check the labels with a fresh query, since
`implement-tickets` may have finished some of them.
