# Tally RS: what to build next

The build list from `RESEARCH-2026-12.md` (2026-12-01), in order. Each item names where it lives;
the research has the why, the competitor it comes from and the owner's ledger cases behind it.
Tick an item in the pull request that builds it. Nothing here is built yet.

Rules that hold for every item: the money rules go in `crates/relay-money`, never in the app
(`apps/tally/CLAUDE.md`); every automatic transfer, merge or category is visible, explained and
undoable; stored enum names stay the Kotlin app's.

## Waiting on the owner

These decide the shape of some items below. Answer them in this file.

- [ ] **Money into investing is not spending?** Default: not spending (a transfer), with an
      optional "Invest $X a month" goal. Gates P0.1 step 3 and P2 "Investing as a choice".
- [ ] **Pace only what is free?** Bills due this period come out of the room on day 1. Changes the
      signature reading on every screen. Gates P1.4.
- [ ] **Merge the manual Chequing and Credit card accounts into the bank-fed ones?** Gates the
      ledger side of P0.3 (the feature itself is built either way).
- [ ] **Two Webtoon bills (Dec 3 and Dec 11):** is one a mistake? Ledger cleanup, no code.
- [ ] **Entry #120** ($3,000 to the owner's own account): Edit, Transfer, To: Investments.
      The owner's own ledger, so not done by an agent.

## P0. Numbers you can trust

- [ ] **P0.1 Transfers to yourself are not spending.** `relay-money/src/plaid.rs`.
  1. Keep Plaid's primary and detailed category and its confidence with the imported line.
  2. Pair any two followed accounts, not only into a credit card: exactly opposite amounts, 3 days
     apart at most, one candidate only. Keep the tombstone handling.
  3. One-sided transfers: `TRANSFER_OUT_INVESTMENT_AND_RETIREMENT_FUNDS`, `TRANSFER_OUT_SAVINGS`,
     `TRANSFER_OUT_ACCOUNT_TRANSFER`, a line passing `payees::looks_like_transfer`, or one naming
     the owner (names set once in Settings; Plaid does not name-match in Canada) becomes a
     transfer to the account a rule names. No rule yet: an expense marked "Transfer?" that goes
     to the review queue (P1.1).
  4. The answer becomes a rule (payee words to a transfer into an account).
  - App: "This was a transfer" on the entry view, with "always for this payee".
  - Tests: the #120 shape (TRANSFER_OUT_ACCOUNT_TRANSFER, "Money transfer sent to ...", no
    matching credit line) lands as a transfer or as "Transfer?", never as plain spending.
- [ ] **P0.2 A bill fed by a bank is matched, not posted.** Bill posting in `relay-money` plus
      matching in `plaid.rs`. A bill whose account Plaid follows waits for the bank's charge and
      marks itself paid when one lands within a few days at about the same amount. A bank line
      after an already-posted bill merges with it: the bank's amount and date, the bill's category
      and note.
- [ ] **P0.3 Link a manual account to its bank account.** When Plaid brings an account, offer
      "Is this your Credit card?". Yes moves the manual entries over, merges duplicates inside the
      window (bank wins, the owner's words stay) and removes the manual account.
- [ ] **P0.4 A duplicate finder that finds them.** `Ledger::duplicates` (`ledger.rs`) wants the
      same day, amount, account and note. Add a pass: same amount and direction, within 3 days,
      across accounts of the same kind, one from the bank and one typed or posted. "These look
      like the same purchase" with Merge and Not the same (remembered).
- [ ] **P0.5 One categoriser for both imports.** One function in `relay-money` that the CSV path
      (`import_logic.rs`) and the Plaid path both call: what the owner did with this payee before
      (`payees::key`, as `from_ledger`), then `payees::guess_category`, then Plaid's category.
      Fixes payroll landing in "Other income".

## P1. Less effort every month

- [ ] **P1.1 Review queue.** A "To review" card on Overview, above Recent, only when something
      needs the owner: uncategorised, "Transfer?", possible duplicates, a new repeating charge.
      The page is a swipe stack with the category chips on the card. The count goes on the bell.
- [ ] **P1.2 Apply to similar.** After a category change or a "This was a transfer", one line
      under the toast offers the same for the other entries from that payee and future ones. Rules
      listed in Settings, Categories, each with what it last matched.
- [ ] **P1.3 Per day under the hero.** "$1,401 left · $45 a day for 31 days"; over pace: "Spend
      under $38 a day to land on budget". From `PaceReading::daily_allowance`.
- [ ] **P1.4 Pace only what is free** (owner's yes first). `relay-money/src/pace.rs` and its tests.
- [ ] **P1.5 Repeating charges found from the ledger.** Same payee, similar amount, monthly or
      weekly, three times: "Track it as a bill?". From Tally's own rows, not Plaid's paid add-on.
- [ ] **P1.6 Budget presets.** A new budget suggests the category's 3-month average, with last
      month and a typed amount beside it.

## UI fixes

Tally's own look (`DESIGN.md`); fixes and additions, not a restyle.

- [ ] **Bug:** Overview's This week card, "This week" overlaps "$1,499 today".
- [ ] **Wording:** "15 days ahead of your money" means over pace and reads as good news. Say "$1,047
      over pace" with the per-day line, and use one vocabulary on Overview and Insights
      (`relay-money/src/copy.rs`; they disagree on the same day today).
- [ ] Per-day line on Overview's month card (P1.3), with "31 days left" beside it.
- [ ] Insights pace chart: a dotted ideal line from 0 to the limit; on day 1, last month's line
      faint behind.
- [ ] To review card (P1.1).
- [ ] Entry view: "This was a transfer", "Same as another entry", and for bank lines a quiet
      "From your bank" with the bank's original text.
- [ ] Accounts: "From your bank" or "Typed by you" on each, and the link prompt (P0.3).
- [ ] Bills: "Paid Nov 8 by Visa" when matched; found repeating charges in a "Found" group.
- [ ] New entry: long-press the + tab for Expense, Income or Transfer; remember the last account
      per category.

## P2. Worth adding

- [ ] Rollover per category, off by default.
- [ ] Home-screen widget: "$X left, $Y a day" and a + (an `AppWidgetProvider` beside
      `TallyActivity.java`).
- [ ] Notifications: over pace in a category, a bill due in 3 days, 75/90/100% of a budget.
- [ ] Lent and borrowed, for e-Transfers to people that are not spending.
- [ ] A fee on a transfer.
- [ ] Investing as a choice: an "Invest $500 a month" line that transfers into Investments fill.

## Not doing

YNAB's full zero-based method, hiding transfers by a category flag, silent auto-detection,
upsells and AI chat, deleting a manual account instead of merging it. Reasons in the research, §6.
