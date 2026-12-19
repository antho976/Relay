//! `money.*` — the Money space's ledger (docs/MONEY.md).
//!
//! The ledger is Tally's, kept by the engine in its own SQLite file (`money.db`); its rules and
//! read shapes are `relay_money`'s. Amounts are minor units, dates `YYYY-MM-DD`, enum values
//! Tally's names. Every mutation emits `money.changed`. What replaces or erases the ledger, or
//! changes its currency, is the person's alone (`Actors::UserOnly`): an agent may read and add
//! entries, never wipe them.
//!
//! Investments (docs/INVESTMENTS.md) are `money.invest.*`, `money.fx.*` and `money.value.set`.
//! Units held and prices are integers at 1e-8 (`relay_money::invest::QTY_SCALE`, `PRICE_SCALE`),
//! FX rates units of `quote` per one `base` at 1e-8 (`RATE_SCALE`). What reads a file on the PC or
//! goes out to the network is the person's alone.
use crate::registry::{Actors, OpMeta, Scope};
use crate::{op, Empty};
use relay_money::model::{AccountType, ActivityType, Registration, TxType};
use relay_money::series::{Series, SeriesQuery};
use relay_money::views::{
    AccountView, ActivityView, Change, ImportAccount, ImportPreview, ImportResult, Lists, Portfolio, Settings, Summary, SyncOut, Tx, TxPage,
};

/// Each op an agent may call comes with the Your data plugin: an agent reads the person's own
/// data only in a project the person switched it on for (`plugins/your-data`). The person, threads
/// and the phone are not gated.
pub const PLUGIN: &str = "your-data";

payload!(#[schemars(rename = "MoneySummaryIn")] SummaryIn {
    /// The day to read the month from; today in the engine's time zone when absent.
    pub today: Option<String>,
});
op!(SummaryOp, "money.summary", SummaryIn => Summary,
    OpMeta::query(Scope::Global, 12, "The Money Home reading: what is left this budget period and its pace, budgets, bills, accounts, goals and recent entries. Posts any bill due by today first").plugin(PLUGIN));
op!(ListsOp, "money.lists", Empty => Lists, OpMeta::query(Scope::Global, 12, "The ledger's accounts (with balances) and categories, for pickers").plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyTxListIn")] TxListIn {
    /// 0 is the current budget period, -1 the one before.
    pub period_offset: Option<i64>,
    /// The first day (`YYYY-MM-DD`) of a range of days in place of the budget period; with no
    /// `to`, the range runs to today.
    pub from: Option<String>,
    /// The last day (`YYYY-MM-DD`) the range takes in; with no `from`, it starts with the budget
    /// period.
    pub to: Option<String>,
    /// Matches the note, category or account in any case and alphabet.
    pub query: Option<String>,
    pub account_id: Option<i64>,
    pub category_id: Option<i64>,
    pub limit: Option<u32>,
    pub today: Option<String>,
});
op!(TxList, "money.tx.list", TxListIn => TxPage, OpMeta::query(Scope::Global, 12, "One budget period's entries, or a range of days', newest first").plugin(PLUGIN));
op!(SeriesOp, "money.series", SeriesQuery => Series,
    OpMeta::query(Scope::Global, 12, "A chart's numbers: spending, income or net by category, week, day or budget period, over one or more periods").plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyTxAddIn")] TxAddIn {
    pub r#type: TxType, #[schemars(extend("x-unit" = "minor"))] pub amount: i64, pub date: String, pub account_id: i64,
    /// Transfers only: the account the money goes to.
    pub to_account_id: Option<i64>,
    /// Expenses and income only.
    pub category_id: Option<i64>,
    pub note: Option<String>,
});
op!(TxAdd, "money.tx.add", TxAddIn => Tx, OpMeta::mutation(Scope::Global, 12, "Add an expense, income or transfer").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyTxUpdateIn")] TxUpdateIn {
    pub id: i64, pub r#type: Option<TxType>, #[schemars(extend("x-unit" = "minor"))] pub amount: Option<i64>, pub date: Option<String>,
    pub account_id: Option<i64>, pub to_account_id: Option<i64>, pub category_id: Option<i64>, pub note: Option<String>,
    /// True takes the category off (an absent `category_id` keeps it); ignored beside one.
    pub clear_category: Option<bool>,
});
result!(#[schemars(rename = "MoneyTxChanged")] TxChanged {
    #[serde(flatten)]
    pub tx: Tx,
    /// The entry as it was before this change: a card shows before → after, and its Undo puts
    /// it back.
    pub previous: Tx,
});
op!(TxUpdate, "money.tx.update", TxUpdateIn => TxChanged, OpMeta::mutation(Scope::Global, 12, "Change an entry; absent fields keep their value. Answers with the entry and how it was before").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyIdIn")] IdIn { pub id: i64 });
op!(TxDelete, "money.tx.delete", IdIn => Empty, OpMeta::mutation(Scope::Global, 12, "Delete an entry (kept as a tombstone for sync)").emits(&["money.changed"]).plugin(PLUGIN));
op!(TxRestore, "money.tx.restore", IdIn => Tx, OpMeta::mutation(Scope::Global, 12, "Bring back a deleted entry: the Undo of money.tx.delete").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyBudgetSetIn")] BudgetSetIn {
    /// Absent: the overall monthly budget.
    pub category_id: Option<i64>,
    /// Zero or less removes the budget.
    #[schemars(extend("x-unit" = "minor"))]
    pub amount: i64,
});
op!(BudgetSet, "money.budget.set", BudgetSetIn => Empty, OpMeta::mutation(Scope::Global, 12, "Set or remove a monthly budget").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyAccountAddIn")] AccountAddIn {
    pub name: String, pub r#type: AccountType, #[schemars(extend("x-unit" = "minor"))] pub opening_balance: Option<i64>,
    /// Investment accounts only: TFSA, RRSP, FHSA…
    pub registration: Option<Registration>,
    /// Where the account is held, e.g. Wealthsimple.
    pub institution: Option<String>,
});
op!(AccountAdd, "money.account.add", AccountAddIn => AccountView,
    OpMeta::mutation(Scope::Global, 12, "Add an account; the first one also seeds Tally's default categories").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyAccountUpdateIn")] AccountUpdateIn {
    pub id: i64, pub name: Option<String>,
    /// Investment accounts only.
    pub registration: Option<Registration>,
    pub institution: Option<String>, pub archived: Option<bool>,
});
op!(AccountUpdate, "money.account.update", AccountUpdateIn => AccountView,
    OpMeta::mutation(Scope::Global, 12, "Rename an account, set its registration or institution, or archive it; absent fields keep their value").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyValueSetIn")] ValueSetIn { pub account_id: i64, pub date: String, #[schemars(extend("x-unit" = "minor"))] pub value: i64 });
op!(ValueSet, "money.value.set", ValueSetIn => AccountView,
    OpMeta::mutation(Scope::Global, 12, "Record what an investment account was worth on a day; a second value the same day replaces the first").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneySettingsSetIn")] SettingsSetIn {
    /// An ISO 4217 code, e.g. CAD.
    pub currency: Option<String>,
    /// The day the budget month starts on, 1 to 28.
    pub month_start_day: Option<i64>,
});
op!(SettingsSet, "money.settings.set", SettingsSetIn => Settings, OpMeta::mutation(Scope::Global, 12, "Change the currency or the day the budget month starts").actors(Actors::UserOnly).emits(&["money.changed"]));
payload!(#[schemars(rename = "MoneyPathIn")] PathIn {
    /// An absolute path on the PC.
    pub path: String,
});
result!(#[schemars(rename = "MoneyImportOut")] ImportOut {
    /// `backup`: a Tally backup, which replaced the ledger.
    pub kind: String, pub transactions: usize, pub accounts: usize,
});
op!(Import, "money.import", PathIn => ImportOut,
    OpMeta::mutation(Scope::Global, 12, "Restore a Tally backup (.json): it replaces the whole ledger, as a restore does on the phone").actors(Actors::UserOnly).emits(&["money.changed"]));
result!(#[schemars(rename = "MoneyExportOut")] ExportOut { pub path: String, pub transactions: usize });
// It writes the whole ledger over any file the person owns: the person's alone, as import is.
op!(Export, "money.export", PathIn => ExportOut,
    OpMeta::mutation(Scope::Global, 12, "Write the ledger as a Tally backup the phone can restore").actors(Actors::UserOnly));
result!(#[schemars(rename = "MoneySampleOut")] SampleOut { pub transactions: usize });
op!(Sample, "money.sample", Empty => SampleOut,
    OpMeta::mutation(Scope::Global, 12, "Load Tally's sample household, only into an empty ledger; its accounts are named Sample").actors(Actors::UserOnly).emits(&["money.changed"]));
op!(Reset, "money.reset", Empty => Empty, OpMeta::mutation(Scope::Global, 12, "Erase the whole ledger").actors(Actors::UserOnly).emits(&["money.changed"]));

payload!(#[schemars(rename = "MoneySyncIn")] SyncIn {
    /// The phone's name, shown on the PC.
    pub device: String,
    /// The phone's first sync with this PC: erase the PC's ledger and take the phone's.
    pub replace: Option<bool>,
    /// The cursor this PC returned last time; 0 the first time.
    pub since: i64,
    /// The generation this PC returned last time; absent the first time. When the PC's ledger
    /// is no longer that one, the sync is refused with `money.sync_stale`, and the phone takes
    /// the PC's ledger whole (`since: 0`, no generation, no changes).
    pub generation: Option<String>,
    /// The phone's rows changed since its last sync, and its tombstones.
    pub changes: Vec<Change>,
    /// At most this many changes in the answer (1 or more). When more are left, the answer says
    /// `more: true` and its `cursor` is where this page ended: ask again from there, and apply
    /// the pages together once `more` is false. Absent, the whole answer at once.
    pub limit: Option<u32>,
});
op!(Sync, "money.sync", SyncIn => SyncOut,
    OpMeta::mutation(Scope::Global, 12, "Tally's two-way sync (docs/MONEY.md): apply the phone's changes, newest edit winning per row, and answer with the PC's changes since the phone's cursor").actors(Actors::UserOnly).emits(&["money.changed"]));

// ── Investments (docs/INVESTMENTS.md) ─────────────────────────────────────

payload!(#[schemars(rename = "MoneyInvestSummaryIn")] InvestSummaryIn {
    /// The day to value the portfolio on; today in the engine's time zone when absent.
    pub today: Option<String>,
});
op!(InvestSummary, "money.invest.summary", InvestSummaryIn => Portfolio,
    OpMeta::query(Scope::Global, 12, "The investments: value, book, gain and income, each account with its money-weighted return, the allocation, holdings, and the TFSA, RRSP and FHSA room left this year").plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyInvestListIn")] InvestListIn {
    pub account_id: Option<i64>, pub r#type: Option<ActivityType>,
    /// `YYYY-MM-DD`: activities on or after it.
    pub since: Option<String>,
    /// 200 when absent.
    pub limit: Option<u32>,
});
result!(#[schemars(rename = "MoneyInvestListOut")] InvestListOut { pub activities: Vec<ActivityView> });
op!(InvestList, "money.invest.list", InvestListIn => InvestListOut,
    OpMeta::query(Scope::Global, 12, "Investment activities (buys, sells, dividends, deposits…), newest first").plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyInvestAddIn")] InvestAddIn {
    pub account_id: i64, pub r#type: ActivityType, pub date: String,
    /// The security, e.g. XEQT; it is made when the ledger does not know it yet.
    pub symbol: Option<String>,
    /// The ledger's when absent.
    pub currency: Option<String>,
    /// Units at 1e-8: 100000000 is one unit.
    #[schemars(extend("x-unit" = "e8"))]
    pub quantity: Option<i64>,
    /// Minor units of `currency`, never negative: the type says which way the money went.
    #[schemars(extend("x-unit" = "minor:currency"))]
    pub amount: i64,
    #[schemars(extend("x-unit" = "minor:currency"))]
    pub fee: Option<i64>, pub note: Option<String>,
    /// `FX` only: what the money became, in `to_currency`.
    #[schemars(extend("x-unit" = "minor:to_currency"))]
    pub to_amount: Option<i64>, pub to_currency: Option<String>,
});
op!(InvestAdd, "money.invest.add", InvestAddIn => ActivityView,
    OpMeta::mutation(Scope::Global, 12, "Record an investment activity in an investment account: a buy, sell, dividend, deposit, fee…").emits(&["money.changed"]).plugin(PLUGIN));
op!(InvestDelete, "money.invest.delete", IdIn => Empty,
    OpMeta::mutation(Scope::Global, 12, "Delete an investment activity (kept as a tombstone, so an imported line is never imported again)").emits(&["money.changed"]).plugin(PLUGIN));
op!(InvestRestore, "money.invest.restore", IdIn => ActivityView,
    OpMeta::mutation(Scope::Global, 12, "Bring back a deleted investment activity: the Undo of money.invest.delete").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyInvestPreviewIn")] InvestPreviewIn {
    /// An absolute path on the PC: a Wealthsimple holdings report, activities export or monthly statement (CSV).
    pub path: String,
    /// A statement names no account: the one it would go into, so lines already there count as duplicates.
    pub account_id: Option<i64>,
});
op!(InvestPreview, "money.invest.preview", InvestPreviewIn => ImportPreview,
    OpMeta::query(Scope::Global, 12, "Read a Wealthsimple file without importing it: its kind, its accounts and the Tally accounts already holding them, and how many lines are new").actors(Actors::UserOnly));
payload!(#[schemars(rename = "MoneyInvestImportIn")] InvestImportIn {
    /// An absolute path on the PC.
    pub path: String,
    /// Where each of the file's accounts goes, by Wealthsimple's account number: an `account_id`,
    /// or a new account when it has none. A number not listed goes to the account already holding it.
    pub accounts: Vec<ImportAccount>,
    /// A statement only: the account it belongs to.
    pub account_id: Option<i64>,
});
op!(InvestImport, "money.invest.import", InvestImportIn => ImportResult,
    OpMeta::mutation(Scope::Global, 12, "Import a Wealthsimple file: holdings, activities, prices and the accounts' values. A line already imported, or imported and deleted, is left out").actors(Actors::UserOnly).emits(&["money.changed"]));
payload!(#[schemars(rename = "MoneyInvestRoomIn")] InvestRoomIn {
    /// TFSA, RRSP or FHSA.
    pub registration: Registration,
    pub year: i32,
    /// The person's figure from CRA My Account (or the Notice of Assessment for an RRSP), minor units. Zero or less removes it.
    #[schemars(extend("x-unit" = "minor"))]
    pub amount: i64,
});
op!(InvestRoom, "money.invest.room", InvestRoomIn => Empty,
    OpMeta::mutation(Scope::Global, 12, "Set or remove the CRA contribution room for a registration and year").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyInvestPriceIn")] InvestPriceIn {
    pub symbol: String, pub date: String,
    /// At 1e-8 of the security's currency's major unit: 3812000000 is 38.12.
    #[schemars(extend("x-unit" = "e8"))]
    pub price: i64,
});
op!(InvestPrice, "money.invest.price", InvestPriceIn => Empty,
    OpMeta::mutation(Scope::Global, 12, "Record a security's price on a day").emits(&["money.changed"]).plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyFxSetIn")] FxSetIn {
    /// ISO 4217 codes: `rate` is units of `quote` for one `base`, at 1e-8.
    pub base: String, pub quote: String, pub date: String, #[schemars(extend("x-unit" = "e8"))] pub rate: i64,
});
op!(FxSet, "money.fx.set", FxSetIn => Empty,
    OpMeta::mutation(Scope::Global, 12, "Record an exchange rate on a day").emits(&["money.changed"]).plugin(PLUGIN));
result!(#[schemars(rename = "MoneyFxFetchOut")] FxFetchOut {
    /// False when a fetch is already on its way.
    pub started: bool,
});
op!(FxFetch, "money.fx.fetch", Empty => FxFetchOut,
    OpMeta::mutation(Scope::Global, 12, "Fetch the US dollar's recent daily rates in Canadian dollars from the Bank of Canada (no key, nothing personal sent) in the background; money.changed follows").actors(Actors::UserOnly).emits(&["money.changed"]));

// ── Bank connections through Plaid (Tally's docs/PLAID.md) ────────────────
//
// The server keeps Plaid's keys and each bank's access token; the phone asks for a link token,
// opens Plaid's sign-in, and hands back the public token. Transactions arrive in the ledger as
// ordinary entries (`plaid:<transaction_id>` uids) and reach every device by `money.sync`. Each op
// that goes out to Plaid is the person's alone. Ids are Plaid's: a bank's is its item id.

result!(#[schemars(rename = "MoneyBankAccount")] BankAccountView {
    /// Plaid's account id.
    pub id: String,
    pub name: String,
    /// The account number's last digits.
    pub mask: String,
    /// Plaid's subtype in words: "checking", "credit card", "tfsa".
    pub kind: String,
    /// Whether its transactions come into the ledger.
    pub follow: bool,
    /// The ledger account (its uid) they go into, once chosen or made.
    pub into: Option<String>,
});
result!(#[schemars(rename = "MoneyBank")] BankView {
    /// Plaid's item id.
    pub id: String,
    pub institution: String,
    /// When its transactions were last read, epoch ms.
    pub last_sync: Option<i64>,
    /// Set when the person must act, e.g. "Sign in to Desjardins again".
    pub problem: Option<String>,
    /// When the bank's consent runs out and it asks for a sign-in again, epoch ms, as Plaid
    /// last said; absent when the bank sets no end. Signing in again before then
    /// (`money.bank.hosted_link` with `bank_id`) moves it.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub expires_at: Option<i64>,
    pub accounts: Vec<BankAccountView>,
});
result!(#[schemars(rename = "MoneyBankListOut")] BankListOut { pub banks: Vec<BankView> });
op!(BankList, "money.bank.list", Empty => BankListOut,
    OpMeta::query(Scope::Global, 12, "The banks connected through Plaid, their accounts and which are followed").plugin(PLUGIN));
payload!(#[schemars(rename = "MoneyBankLinkTokenIn")] BankLinkTokenIn {
    /// The Android app asking, as listed in Plaid's dashboard.
    pub android_package_name: String,
    /// The name Plaid's sign-in shows, e.g. Tally.
    pub client_name: String,
});
result!(#[schemars(rename = "MoneyBankLinkTokenOut")] BankLinkTokenOut { pub link_token: String });
op!(BankLinkToken, "money.bank.link_token", BankLinkTokenIn => BankLinkTokenOut,
    OpMeta::mutation(Scope::Global, 12, "A Plaid link token for the sign-in on an Android phone").actors(Actors::UserOnly));
payload!(#[schemars(rename = "MoneyBankExchangeIn")] BankExchangeIn {
    /// The one-time token Plaid's sign-in handed the phone.
    pub public_token: String,
    pub institution_id: Option<String>,
    pub institution_name: Option<String>,
});
result!(#[schemars(rename = "MoneyBankOut")] BankOut { pub bank: BankView });
op!(BankExchange, "money.bank.exchange", BankExchangeIn => BankOut,
    OpMeta::mutation(Scope::Global, 12, "Trade Plaid's public token for a connection the server keeps; its accounts start unfollowed").actors(Actors::UserOnly));
payload!(#[schemars(rename = "MoneyBankFollow")] BankFollow {
    /// Plaid's account id.
    pub id: String,
    pub follow: bool,
    /// A ledger account uid to write into; absent, the account an import made for it, else a new one.
    pub into: Option<String>,
});
payload!(#[schemars(rename = "MoneyBankAccountsIn")] BankAccountsIn {
    pub bank_id: String,
    /// The first day (`YYYY-MM-DD`) to bring in; absent, whatever Plaid holds.
    pub since: Option<String>,
    pub accounts: Vec<BankFollow>,
});
op!(BankAccounts, "money.bank.accounts", BankAccountsIn => BankOut,
    OpMeta::mutation(Scope::Global, 12, "Choose which of a bank's accounts to follow and where each lands; the first read starts in the background").actors(Actors::UserOnly).emits(&["money.changed"]));
op!(BankRefresh, "money.bank.refresh", Empty => Empty,
    OpMeta::mutation(Scope::Global, 12, "Read every connected bank now, in the background; money.changed follows what it writes").actors(Actors::UserOnly).emits(&["money.changed"]));
payload!(#[schemars(rename = "MoneyBankIdIn")] BankIdIn { pub bank_id: String });
op!(BankRemove, "money.bank.remove", BankIdIn => Empty,
    OpMeta::mutation(Scope::Global, 12, "Disconnect a bank, at Plaid as well; entries already written stay").actors(Actors::UserOnly));
payload!(#[schemars(rename = "MoneyBankHostedLinkIn")] BankHostedLinkIn {
    pub client_name: String,
    /// Where Plaid's page sends the browser at the end, e.g. tallyrs://banks.
    pub completion_redirect_uri: Option<String>,
    /// A bank already connected, to sign in to again (Plaid's update mode): its login is renewed
    /// in place, nothing is exchanged, and its accounts and choices stay. Absent: a new bank.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub bank_id: Option<String>,
});
result!(#[schemars(rename = "MoneyBankHostedLinkOut")] BankHostedLinkOut {
    pub link_token: String,
    /// Plaid's page for that token, to open in the browser.
    pub hosted_link_url: String,
    /// When the token stops working, epoch ms.
    pub expires_at: Option<i64>,
});
op!(BankHostedLink, "money.bank.hosted_link", BankHostedLinkIn => BankHostedLinkOut,
    OpMeta::mutation(Scope::Global, 12, "A Plaid sign-in on a page Plaid hosts, for a phone without Plaid's SDK, for a new bank or (with bank_id) to sign in to one again; money.bank.link_status says how it went").actors(Actors::UserOnly));
payload!(#[schemars(rename = "MoneyBankLinkStatusIn")] BankLinkStatusIn { pub link_token: String });
result!(#[schemars(rename = "MoneyBankLinkStatusOut")] BankLinkStatusOut {
    /// waiting, connected, exited or expired.
    pub state: String,
    /// The new connection (or the bank signed in to again), when connected.
    pub bank: Option<BankView>,
    /// Plaid's reason, when exited.
    pub problem: Option<String>,
});
op!(BankLinkStatus, "money.bank.link_status", BankLinkStatusIn => BankLinkStatusOut,
    OpMeta::mutation(Scope::Global, 12, "How a hosted sign-in went; once connected, the bank is kept as money.bank.exchange keeps it (asked again, the same bank)").actors(Actors::UserOnly));

entries!(
    SummaryOp, ListsOp, TxList, SeriesOp, TxAdd, TxUpdate, TxDelete, TxRestore, BudgetSet, AccountAdd, AccountUpdate, ValueSet, SettingsSet,
    Import, Export, Sample, Reset, Sync, InvestSummary, InvestList, InvestAdd, InvestDelete, InvestRestore, InvestPreview, InvestImport,
    InvestRoom, InvestPrice, FxSet, FxFetch, BankList, BankLinkToken, BankExchange, BankAccounts, BankRefresh, BankRemove,
    BankHostedLink, BankLinkStatus,
);
