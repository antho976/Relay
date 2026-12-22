# What the other money apps do, and what Tally should take (2026-12-01)

Asked for by the owner: "Research apps like Tally RS in deep detail. What they do great, how they
work, why they work ... I want to make the app as good and streamlined as possible, look for UI too
... when I transfer to my other bank to invest it thinks I lost 3k."

How this was made: three research passes over help centres, docs and reviews (about 30 apps), the
owner's live ledger read through `money.*` on 2026-12-01, Tally RS's code at `7e09896`, and
screenshots of every main screen (`cargo run -- --shot`, sample ledger). Reddit could not be read
directly; user sentiment comes from Trustpilot, G2, feature boards and press. Monarch's, Empower's
and Firefly's help centres refused automated reads, so their points are from search excerpts and
marked "(secondhand)". Prices are left out: they conflict across sources and none of it matters for
a one-person app.

Contents:

1. [Your ledger today: what is wrong and why](#1-your-ledger-today-what-is-wrong-and-why)
2. [The apps, one by one](#2-the-apps-one-by-one)
3. [Why the good ones work: the patterns](#3-why-the-good-ones-work-the-patterns)
4. [What Tally should change, in order](#4-what-tally-should-change-in-order)
5. [UI: what to change on the screens](#5-ui-what-to-change-on-the-screens)
6. [What not to copy](#6-what-not-to-copy)
7. [Decisions for the owner](#7-decisions-for-the-owner)
8. [Sources](#8-sources)

---

## 1. Your ledger today: what is wrong and why

Read from the PC's copy of the ledger (the same rows as the phone and the server).

### 1.1 The $3,000 "loss" (the one you reported)

Entry #120, 2026-11-23: "Money transfer sent to /(your name) /", **EXPENSE $3,000.00**, from
the bank-fed chequing account, no category. November reads $3,261 spent against a
$350 limit, so almost all of it is this one entry.

Why: entries from the bank arrive through Plaid on the server (`crates/relay-money/src/plaid.rs`).
That path turns a bank line into a TRANSFER in exactly one case: two halves that both reach Tally,
one of them into a followed **credit card** (the `a.type = 'CREDIT'` test in the pairing query).
A transfer to another bank, or to a broker, has only one half in Tally, so it falls through to
"positive amount = EXPENSE". Plaid very likely labelled it `TRANSFER_OUT_*` (for an investment
account Plaid has `TRANSFER_OUT_INVESTMENT_AND_RETIREMENT_FUNDS`), but `category_for` maps every
`TRANSFER_*` to "no category" and keeps it an expense. The raw Plaid category is not stored, so
this cannot be confirmed after the fact.

Tally already has the right destination: an account named **Investments** (type INVESTMENT,
balance 0). A transfer chequing → Investments would read as zero spending *and* show up on Investments
as a contribution (`invest.rs` counts Tally transfers into an investment account as money put in).

The CSV import would have got this right: `payees::looks_like_transfer` catches "transfer",
"virement" and friends (and never an Interac e-Transfer to a person). **The Plaid path uses none of
the CSV path's intelligence**: no transfer words, no learning categories from your own past
entries, no `guess_category`. That is the root of 1.1, 1.3 and 1.4.

### 1.2 Subscriptions counted twice

| Manual "Credit card" (bill auto-posted) | Plaid's Visa (the real charge) |
|---|---|
| Render $10.58, Nov 1 | Render $10.40, Nov 2 |
| Webtoon $16.09, Nov 3 | Webtoon $16.09, Nov 4 |
| YouTube Premium $11.95, Nov 6 | YouTube Premium $11.95, Nov 8 |

Your bills (Webtoon, YouTube Premium, Render) have `auto_post` on, so each posts its own entry on
the manual "Credit card" account on the due day. Then Plaid brings the real charge on the bank's Visa.
Plaid's "already imported" check needs the **same account**, and Tally's duplicate finder
(`Ledger::duplicates`) needs the same day, amount, account *and* note, so neither sees these.

Underneath: the manual accounts "Chequing" and "Credit card" are the same real accounts Plaid now
follows as the bank-fed chequing and Visa accounts. Net worth counts both.

### 1.3 Payroll filed as "Other income"

"Payroll /(employer)" arrives as INCOME / Other income. Plaid's category was probably not
`INCOME_WAGES` (Canadian direct deposits often come as `TRANSFER_IN_DEPOSIT` or plain `INCOME`).
The CSV path's income rules would map "payroll"/"paie" to Salary; the Plaid path does not ask them.

### 1.4 Your categories are ignored

You file Patreon, YouTube and Webtoon under **Subscriptions**; Plaid's entries put the same
merchants under **Entertainment**. The CSV import looks at what you did with that payee before
(`from_ledger`); the Plaid path does not.

### 1.5 Small ones

- An Interac e-Transfer to a friend ($60) and "Render" sit uncategorised with nothing asking
  you to file them.
- Two Webtoon bills exist (due Dec 3 and Dec 11).

---

## 2. The apps, one by one

For each: the idea, what it does great, how, and why it works. "Steal" marks what fits Tally.

### Big apps

**YNAB (You Need A Budget)**: zero-based envelopes.
- Idea: every dollar you have gets a job ("Ready to Assign"); you budget money you already hold,
  not money you expect. Age of Money measures how far ahead of your pay you live.
- Great at: changing behaviour. The method is taught (videos, workshops), and the Four Rules make
  overspending a decision ("roll with the punches": move money from another category).
- Transfers: an account is *on budget* or a *tracking* account. Between two on-budget accounts a
  transfer needs no category. On-budget → tracking (an investment) **needs a category**, because
  money leaves the plan. First transfer between two linked accounts imports as a normal line; once
  you change its payee to the account, later ones are matched by that payee.
- Duplicates: a manual entry matches an import with the **same amount within 10 days**, same
  account; the bank's amount is kept, your payee, memo and date stay.
- Weak: no pace reading at all, steep learning curve, Canadian banks are "harder", price.
- Why it works: it turns a passive report into one weekly ritual with clear rules.
- Steal: the 10-day match that keeps *your* note and category; "money into investing is a choice".

**Monarch Money**: the Mint replacement.
- Idea: everything in one place (budgets, net worth, investments, couples). Two budget styles you
  can switch: **Flex** (fixed, non-monthly, flexible; you watch only the flexible number) or a limit
  per category.
- Great at: the **review flow**. New transactions are "needs review"; on mobile you swipe right to
  mark reviewed and left to skip, with category, tags, notes and split on the card. Rules match
  merchant or statement text and can rename, recategorise, tag or hide.
- Transfers: a **Transfers group** (Transfer, Credit Card Payment, your own like "Savings
  transfer") that never counts in budgets or cash flow. It auto-detects many transfers, sometimes
  wrongly, and asks you to check unmatched ones (secondhand).
- Recurring: detected from transactions, approved by you, shown as a calendar and an
  upcoming/completed list; a push three days before.
- Weak: bank connections (most-cited complaint), support, a Canadian reviewer found it unusable.
- Why it works: Flex budgeting removes the noise of fixed bills from the daily question, and the
  review queue makes "is my data right" a 30-second habit.
- Steal: the review queue with swipes; Flex's split between fixed and flexible.

**Copilot Money**: the design benchmark (iOS only, US only).
- Idea: monthly category budgets with one headline, **Free to Spend**: what you can still spend
  without going over this month.
- Dashboard, in order: a chart of this month with a **dotted ideal-pace line against your solid
  actual line**; **To Review**; Budgets; Upcoming recurrings (a horizontal strip); Net this month
  versus last month by the same day.
- Great at: categorisation that learns. Change a category and it asks whether to make a rule for
  the bank category or the transaction name, for past and future. "**Mark as Internal Transfer**"
  can apply to similar transactions by name.
- Transfers: three types, Income, Internal Transfer, Regular. Internal transfers are out of
  budgets. Brokerage accounts often send no transactions, so the checking side is the only half you
  see: you mark it Internal Transfer.
- Why it works: one number, one chart that answers "on pace?" at a glance, and every correction
  teaches the app so you correct less each month.
- Steal: the ideal-pace line, "apply to similar", the To Review card on the home screen.

**Rocket Money**: subscriptions first.
- Idea: find every recurring charge and cancel the ones you forgot. Budgets came later.
- Transfers: tagged "Internal Transfers" automatically; a set of **non-spending categories**
  (Transfers, Income, Reimbursements, Ignored). A payment to a card it does not see goes to a
  spending category.
- Weak: US only, billing and cancellation complaints.
- Why it works: the first session saves money (a forgotten subscription), which earns the next.
- Steal: a "money that repeats" list built from what the bank shows, not only from what you typed.

**Quicken Simplifi**: the Spending Plan, in Canada since 2024.
- Idea: Income − Bills − Planned spending − Goals = **Available**, with a daily average. Reads only
  this month's transactions, not balances (like Tally).
- Plan layout: Income; Bills; Planned Spend; Other Spend; Goals; Left This Month. Unspent planned
  money returns at month end unless the category rolls over.
- Transfers: neither income nor expense by design; per-transaction "Exclude from Spending Plan";
  excluded items stay visible under "Excluded this month".
- Weak: users find that excluding a card payment *raises* "available", which feels wrong.
- Why it works: bills are subtracted up front, so the number left is genuinely free.
- Steal: bills taken out of the room before the month starts.

**Empower** (net worth first, US only): free investment and net-worth dashboard; "Cash Flow"
leaves out transfers, card payments, 401k contributions and savings **by default**. Editing a
category offers a rule "for future and past". Steal: the default that savings and investing are not
spending.

**Mint** (closed March 2024): users left when budgets disappeared in the move to Credit Karma.
What they missed: monthly budgets with their own categories, and the upcoming-bills view. Most went
to Monarch, YNAB, Simplifi. Lesson: the budget and the bills are the product; dashboards are not.

### Mid-size apps

**Lunch Money**: a category has flags: *treat as income*, *exclude from budget*, *exclude from
totals*. A "Payment, Transfer" category with both exclusions is the recommended way to keep moves
out. No automatic transfer detection (its most-voted requests are auto-detect and auto-linking a
manual entry to the synced one). Budget presets: a fixed amount, last month, or the **3-month
average**. Steal: the 3-month-average preset; a calendar of spending.

**Actual Budget** (open source, local-first, like Tally): a transfer is picking *the other
account* as the payee; the other half is made for you, and deleting one deletes both. Historical
pairing script: different accounts, exactly opposite amounts, **within 3 days**, one match only.
Import: the bank's id first; otherwise close date, same amount, similar payee; **the imported line
wins and a matched manual entry takes the bank's date**. Steal: the 3-day pairing rule and the
import-wins merge.

**Toshl**: the closest to Tally's question. One big **Left to spend** with **Left per day** under
it (left ÷ days remaining). Overspent: the figure turns red and the small line becomes "**reduce
spending to** $X a day". A switch decides whether planned (upcoming) expenses already count. Drag
the + up to choose Expense, Income or Transfer. Steal: left per day under the hero; the overspent
wording.

**PocketGuard**: "Leftover" = income − bills − budgets − goals, plus a **pace warning**. An "Other"
bucket that cannot be deleted catches unbudgeted spending. "Don't count" per transaction. Weak:
Canadian bank sync.

**Goodbudget**: envelopes with the identity *accounts = envelopes + unallocated*, which makes the
number auditable. **Match**: combine a bank line with a manual entry, keeping the bank's data and
your notes. Steal: Match.

**Money Lover**: per-category recommended daily spend, and a chart of **recommended vs projected vs
actual** daily spending; alerts near the limit; home-screen widgets for quick add.

**Wallet (BudgetBakers)**: matches transfers between connected accounts by description, amount and
time; **an unmatched half shows as an expense** (the same failure Tally has). A manual fix teaches
it for similar future lines.

**Firefly III** (self-hosted): double entry; a transfer only between two of your asset accounts,
otherwise it is a withdrawal to an "expense account". Deleted lines still count for duplicate
detection (Tally's tombstones already do this).

**Tiller** (spreadsheet): a category *type* "Transfer" nets to zero and is excluded from budgets.

**Wealthsimple Spend** (Canada, free): investment accounts never count as spending; you can hide a
transaction from analysis; rules by amount or merchant. Sources disagree on whether e-Transfers
count.

**Spendee, Emma, Cleo, Fina, KOHO, Moka, EveryDollar, Goodbudget's peers**: nothing Tally lacks
that the apps above do not cover better. Spendee's alerts at 75%, 90%, 100% are worth noting;
EveryDollar's users complain transfers count as spending, the same bug.

### Small apps worth a look

**Cashew** (open source, Android, much praised): budgets with custom periods, **"Custom Titles"**
(a name auto-assigns a category: a one-line rule), choose which transactions count in a budget,
upcoming/subscription/repeating types, borrowed and lent money, deep links that open a pre-filled
entry, a customisable home with widgets. Steal: title → category rules; lent/borrowed.

**Bluecoins** (Android, offline): Expense / Income / Transfer, a **fee on a transfer** (ATM fees),
scheduled transactions, CSV/QIF. 4.5 from ~38k ratings on speed and privacy alone.

**Realbyte Money Manager**: daily-spend calendar, configurable month start, PC access over Wi-Fi.

---

## 3. Why the good ones work: the patterns

1. **One number, with its reading.** Copilot's Free to Spend, Toshl's Left to spend, Simplifi's
   Available, PocketGuard's Leftover. Each is "what is left", never "what you spent". The good ones
   put a **per-day** figure next to it, because "$11 a day" tells you what to do at the till and
   "$350 left" does not. Tally computes `daily_allowance` already and does not show it on Overview.
2. **Fixed money is taken out first.** Monarch's Flex, Simplifi's Bills line, PocketGuard's
   Leftover, Toshl's planned switch. Rent on day 1 should not make the month "15 days ahead"; the
   room you pace is what is left *after* what is already committed.
3. **Transfers are a type, not a category.** Every app that gets it right (Copilot, Rocket Money,
   Simplifi, Monarch, Actual) has a kind of entry that never counts. Monarch's own help warns that
   "excluded from budget" is not the same as "not spending". Tally already has the type; the gap is
   only in *detecting* it.
4. **An unmatched half is the classic bug.** Wallet, EveryDollar and Lunch Money users all report
   Tally's exact problem. Every app that documents the case treats a one-sided transfer as spending
   until you say otherwise, so the winning move is to **ask once and remember**.
5. **The bank line wins, your words stay.** YNAB, Actual and Goodbudget agree: when a manual entry
   and a bank line are the same purchase, keep the bank's amount and date and keep your note and
   category. Never two copies, never a silent delete.
6. **Every correction teaches.** Copilot and Empower ask "apply to similar, past and future?"
   after an edit. Monarch has rules; Cashew has title rules. Users who correct less trust more.
7. **A review queue makes data quality a habit.** Monarch's swipes and Copilot's To Review turn
   "is this right?" into a 30-second job, and the budget is only as honest as that queue.
8. **Bills come from what the bank shows.** Rocket Money and Monarch find repeating charges from
   transactions and *match* them, rather than posting a second copy.
9. **The pace chart has an ideal line.** Copilot's dotted line and Money Lover's three lines show
   "on pace?" without reading a number.
10. **What fails everyone: bank sync.** Every app's top complaint. Tally's CSV import and manual
    entry are the safety net; keep them first-class.

---

## 4. What Tally should change, in order

Each item says where it lives. P0 fixes wrong numbers; P1 removes effort; P2 adds value.

### P0. Numbers you can trust

**P0.1 Transfers out of a bank to yourself are not spending** (your $3,000).
In `relay-money/src/plaid.rs`, layered:
1. *Store the facts*: Plaid's primary and detailed category and its confidence on the entry (or in
   `plaid.db`), so every automatic decision can be explained and undone.
2. *Pair any two followed accounts*, not just into a credit card: exactly opposite amounts, 3 days
   apart at most, one candidate only (Actual's rule). The existing tombstone trick stays.
3. *One-sided transfers*: a line Plaid labels `TRANSFER_OUT_INVESTMENT_AND_RETIREMENT_FUNDS`,
   `TRANSFER_OUT_SAVINGS` or `TRANSFER_OUT_ACCOUNT_TRANSFER`, or whose words pass
   `payees::looks_like_transfer` (which already refuses Interac to a person), or that names the
   owner ("sent to /(your name)/"; the owner's names set once in Settings, since Plaid does not
   name-match in Canada) becomes a **transfer to the account a rule names**. With no rule yet:
   written as an expense **marked "Transfer?"** and put in the review queue (P1.1), never silently
   spent and never silently hidden.
4. *Remember*: the answer becomes a rule (payee words → transfer to Investments). The next $3,000
   to your broker files itself.

In the app: the entry view gets **"This was a transfer"**, which turns an expense into a transfer
to a chosen account in one tap and offers "always for this payee". Today you can do it only by
opening Edit, switching to Transfer and picking the To account, and nothing is remembered.

Fix for #120 now: open it, Edit, Transfer, To: Investments. (Not done by this session: it is your
ledger.)

**P0.2 A bill that a bank feeds is matched, not posted.** When the bill's account is followed by
Plaid (or once the manual account is linked, P0.3), an auto-posted bill waits for the bank's charge
and **marks itself paid** when one arrives within a few days at about the same amount (Render moved
$10.58 → $10.40). If the bank line comes after a posted bill, the two merge: the bank's amount and
date, the bill's category and note (YNAB / Actual / Goodbudget). Where: `plaid.rs` matching plus the
bill posting in `relay-money`.

**P0.3 Link a manual account to the bank one.** When Plaid brings the bank's Visa, offer: "Is this
your *Credit card*?" Yes merges them: the manual account's entries move over, duplicates inside the
merge window merge (bank wins, your words stay), the manual account goes. Lunch Money and YNAB both
offer this at connect time. Here it also fixes net worth.

**P0.4 A duplicate finder that finds duplicates.** `Ledger::duplicates` wants the same day,
amount, account and note. Add a second pass: same amount, opposite of nothing (same direction),
**within 3 days, across accounts of the same kind**, one from the bank and one typed or posted.
Shown as "These look like the same purchase" with **Merge** and **Not the same** (remembered). Your
three November pairs would all show.

**P0.5 The Plaid path asks the same questions as the CSV path.** Before Plaid's category, use
(a) what you did with this payee before (`payees::key` and the ledger, like `from_ledger`), then
(b) `guess_category` (payroll → Salary, Patreon → Subscriptions), then (c) Plaid's category. One
function both imports call, in `relay-money`, so they can never drift apart again.

### P1. Less effort every month

**P1.1 A review queue.** A "To review" card on Overview when anything needs you: uncategorised
entries, "Transfer?" entries, possible duplicates, a new repeating charge. The page is a stack you
**swipe** (right: looks right; left: later) with the category chips on the card, as Monarch does.
The bell already exists; the count goes on it.

**P1.2 "Apply to similar".** After you change an entry's category (or make it a transfer), one line
under the toast: "Do the same for 4 other Patreon entries and future ones?" That writes a rule.
Rules list in Settings → Categories, each with what it matched last.

**P1.3 Per day, under the hero.** Overview's month card: "$1,401 left · **$45 a day** for 31
days". Over pace: "Spend under $38 a day to land on budget" (Toshl). The data is
`PaceReading::daily_allowance`, already computed.

**P1.4 Pace only what is free.** Bills due this period are taken out of the room on day 1 and
shown as their own line ("$1,584 in bills, $1,316 to spend"); the pace runs on what is left.
Rent then never makes day 1 read "15 days ahead". (This is Flex / Spending Plan. It is a rule
change in `relay-money/src/pace.rs` and its Kotlin-era tests, so it wants the owner's yes.)

**P1.5 Repeating charges found from the bank.** Same payee, similar amount, monthly or weekly,
three times: "Looks like a subscription: Webtoon $16.09 a month. Track it as a bill?" Plaid's
`/transactions/recurring/get` does this server-side but is a paid add-on; Tally can do it from its
own rows.

**P1.6 Budget presets.** A new budget suggests the 3-month average for its category, with last
month and a typed amount beside it (Lunch Money).

### P2. Worth adding

- **Rollover per category** (Copilot, Lunch Money, Actual): unspent Dining carries into next
  month, or overspending comes out of it. Off by default.
- **Home-screen widget and quick tile**: "$X left, $Y a day" and a + that opens New entry. Every
  fast-entry app has one; on Android this needs a small Java/Kotlin `AppWidgetProvider` beside
  `TallyActivity.java`.
- **Notifications**: "Over pace in Dining by $40 with 9 days left", a bill due in 3 days (Monarch),
  75 / 90 / 100% of a budget (Spendee). Needs the background work README lists as not done.
- **Lent and borrowed** (Cashew): "Sam owes you $60" for e-Transfers to people that are not
  spending.
- **Fee on a transfer** (Bluecoins).
- **Investing as a choice**: a goal or budget line "Invest $500 a month" that a transfer into
  Investments fills, so investing shows as progress rather than as nothing (see §7).

---

## 5. UI: what to change on the screens

From the screenshots (sample ledger, 540×1170) and the house style. Kept to Tally's own look
(DESIGN.md, "Premium, dark and light"): these are fixes and additions, not a restyle.

1. **Bug: "This week" collides with "$1,499 today"** in Overview's This week card: the label and
   the figure overlap. The figure needs to sit under the label or the label shorten to "Week".
2. **"15 days ahead of your money" reads as good news.** It means *over pace*. Say it the way the
   rest of Tally does: "$1,047 over pace" with "$45 a day for 30 days to land on budget". Overview
   and Insights also disagree on the same day ("15 days ahead" on Overview, "Behind by $117" on
   Insights): one vocabulary everywhere, from `relay-money/src/copy.rs`.
3. **Overview's month card has the answer but not the action.** Add the per-day line (P1.3); move
   "31 days left" next to it.
4. **The pace chart needs its ideal line** on Insights: a dotted straight line from 0 to the limit,
   your actual line over it (Copilot). On day 1 with one point the chart is empty: draw last
   month's line faint behind it instead.
5. **A "To review" card** (P1.1) goes on Overview above Recent when there is something, and is
   absent when there is not.
6. **The entry view** (tap an entry) gets the actions that matter for bank lines: "This was a
   transfer", "Same as another entry" (merge), and for bank entries a quiet "From your bank" line
   with the bank's original text, so you can tell what Tally changed.
7. **Accounts shows "From your bank" vs "Typed by you"** on each account, and the link-or-merge
   prompt (P0.3) when they overlap.
8. **Bills**: a bill fed by the bank shows "Paid Nov 8 by Visa" (matched) rather than a
   second posted entry; repeating charges Tally found sit in a small "Found" group at the bottom.
9. **New entry** is already strong (amount first, "$1,401 left this month after this", Usual
   chips, keypad, one Save): keep it. Two additions from the fast apps: a long-press on the + tab
   for Expense / Income / Transfer (Toshl), and the last-used account remembered per category.

Not proposed: a new palette, new pictures, or moving the tabs. The look was chosen on 2026-11-19
and nothing in this research argues against it; Copilot, the design benchmark, is close to it.

---

## 6. What not to copy

- **YNAB's full zero-based method.** It works by demanding a weekly ritual; Tally's promise is
  "logging is free" and one question. Take its matching, not its method.
- **Hiding transfers by category flag** (Lunch Money, Tiller). Tally has a real transfer type;
  keep it.
- **Silent auto-detection with no review** (Monarch's "sometimes wrong"). Every automatic
  transfer or merge is visible, reversible and explained.
- **Upsells, bill negotiation, AI chat, credit scores.** Nothing for one person's own app.
- **Deleting the manual twin.** Merge it so your note and category survive.

---

## 7. Decisions for the owner

1. **Is money into investing "spending"?** YNAB says yes (it leaves your plan); Monarch, Copilot,
   Simplifi, Empower and Wealthsimple say no. Tally's own rule says a transfer counts as neither,
   so the default here is **no**, with an optional "Invest $X a month" goal that transfers fill.
2. **Pace only what is free (P1.4)?** It changes the signature reading on every screen.
3. **Merge the manual Chequing and Credit card accounts** into the bank-fed ones (P0.3), or keep
   them for cash and another card?
4. **Two Webtoon bills** (Dec 3 and Dec 11): one is probably meant to go.

---

## 8. Sources

Plaid: taxonomy CSV https://plaid.com/documents/pfc-taxonomy-all.csv ; transactions API
https://plaid.com/docs/api/products/transactions/ ; identity (no name match in Canada)
https://plaid.com/docs/api/products/identity/ ; recurring https://plaid.com/blog/recurring-transactions/

YNAB: https://support.ynab.com/en_us/transfer-transactions-a-guide-HJOsZz4Jj ;
https://support.ynab.com/en_us/approving-and-matching-transactions-a-guide-ByYNZaQ1i ;
https://support.ynab.com/en_us/account-types-an-overview-BkmGM0qCq

Monarch (secondhand): https://help.monarch.com/hc/en-us/articles/360048393292 ;
https://www.monarch.com/review-on-the-go-and-smart-split ;
https://www.monarch.com/track-recurring-bills-and-subscriptions

Copilot: https://help.copilot.money/en/articles/3971267-transaction-types ;
https://help.copilot.money/en/articles/6045480-dashboard-tab-overview ;
https://help.copilot.money/en/articles/13978302 (rules)

Rocket Money: https://help.rocketmoney.com/en/articles/3584527-working-with-credit-card-payments-transfers ;
https://help.rocketmoney.com/en/articles/10770105-understanding-non-spending-categories-in-your-budget

Simplifi: https://support.simplifi.quicken.com/en/articles/5142302-handling-transfers-in-the-spending-plan ;
https://support.simplifi.quicken.com/en/articles/4212702-understanding-your-spending-plan ;
https://support.simplifi.quicken.com/en/articles/4901071-how-to-resolve-duplicate-transactions

Empower: https://support-personalwealth.empower.com/hc/en-us/articles/201169700

Lunch Money: https://support.lunchmoney.app/setup/categories/category-properties ;
https://feedback.lunchmoney.app/transactions/p/auto-link-manually-created-transactions-to-synced-transactions

Actual: https://actualbudget.org/docs/transactions/transfers ;
https://actualbudget.org/docs/advanced/scripts/modify-transfers ;
https://actualbudget.org/docs/transactions/importing

Toshl: https://toshl.com/blog/left-to-spend-the-gist-of-your-finances-in-one-number-web-app/

PocketGuard: https://pocketguard.com/help/leftover/

Goodbudget: https://goodbudget.com/blog/2025/10/match-duplicate-transactions-on-web-and-iphone/

Tiller: https://help.tiller.com/en/articles/432687-understanding-transfers

Firefly III: https://docs.firefly-iii.org/references/firefly-iii/transaction-types/

Wealthsimple: https://help.wealthsimple.com/hc/en-ca/articles/49929213964571-Track-and-categorize-your-spending

Cashew: https://github.com/jameskokoska/Cashew

Desjardins transaction codes: https://www.desjardins.com/en/accounts-services/documents-statements/transaction-codes.html
