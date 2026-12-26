const STORAGE_KEY = "novabank_atm_accounts_v1";
const DAILY_LIMIT = 50000;

const todayStr = () => new Date().toISOString().slice(0, 10);
const nowTimestamp = () => new Date().toLocaleString();
const fmtRs = (n) => "Rs " + Number(n).toLocaleString("en-PK", { minimumFractionDigits: 2, maximumFractionDigits: 2 });

function defaultAccounts() {
  const today = todayStr();
  return [
    { accountNumber: 1001, holderName: "Ali Khan", pin: "1234", balance: 10000, dailyWithdrawn: 0, lastWithdrawDate: today, history: [] },
    { accountNumber: 1002, holderName: "Sara Ahmed", pin: "5678", balance: 25000, dailyWithdrawn: 0, lastWithdrawDate: today, history: [] }
  ];
}

function loadAccounts() {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    if (!raw) return defaultAccounts();
    const parsed = JSON.parse(raw);
    return Array.isArray(parsed) && parsed.length ? parsed : defaultAccounts();
  } catch {
    return defaultAccounts();
  }
}

function saveAccounts() {
  localStorage.setItem(STORAGE_KEY, JSON.stringify(accounts));
}

let accounts = loadAccounts();
let currentAccNo = null;
let activeInput = document.getElementById("pinInput");

const views = document.querySelectorAll(".view");
const showView = (id) => {
  views.forEach((v) => v.classList.toggle("active", v.id === id));
};

function currentAccount() {
  return accounts.find((a) => a.accountNumber === currentAccNo) || null;
}

function resetDailyIfNeeded(acc) {
  const today = todayStr();
  if (acc.lastWithdrawDate !== today) {
    acc.dailyWithdrawn = 0;
    acc.lastWithdrawDate = today;
  }
}

function recordTx(acc, type, amount, note) {
  acc.history.unshift({ timestamp: nowTimestamp(), type, amount, note });
  if (acc.history.length > 25) acc.history.pop();
  updateReceipt(acc, type, amount, note);
}

function updateReceipt(acc, type, amount, note) {
  const receipt = [
    "------ NOVABANK ATM ------",
    `DATE : ${nowTimestamp()}`,
    `ACC  : #${acc.accountNumber} (${acc.holderName})`,
    `TYPE : ${type}`,
    `AMT  : ${fmtRs(amount)}`,
    `NOTE : ${note}`,
    `BAL  : ${fmtRs(acc.balance)}`,
    "--------------------------"
  ].join("\n");
  document.getElementById("receiptContent").textContent = receipt;
}

function flashDispenser(text) {
  const tray = document.getElementById("cashTray");
  const trayText = document.getElementById("cashTrayText");
  tray.classList.add("dispensing");
  trayText.textContent = text;
  setTimeout(() => {
    tray.classList.remove("dispensing");
    trayText.textContent = "READY";
  }, 2800);
}

function renderDashboard() {
  const acc = currentAccount();
  if (!acc) return;
  resetDailyIfNeeded(acc);
  document.getElementById("holderName").textContent = acc.holderName;
  document.getElementById("accBadge").textContent = `Acc #${acc.accountNumber}`;
  document.getElementById("balanceDisplay").textContent = fmtRs(acc.balance);
  document.getElementById("limitText").textContent = `${fmtRs(acc.dailyWithdrawn)} / ${fmtRs(DAILY_LIMIT)}`;
  const pct = Math.min(100, (acc.dailyWithdrawn / DAILY_LIMIT) * 100);
  document.getElementById("limitFill").style.width = `${pct}%`;
}

function renderStatement() {
  const acc = currentAccount();
  const list = document.getElementById("statementList");
  list.innerHTML = "";
  if (!acc || acc.history.length === 0) {
    list.innerHTML = '<p class="muted">No transactions recorded yet.</p>';
    return;
  }
  acc.history.forEach((tx) => {
    const isCredit = tx.type === "DEPOSIT" || tx.type === "TRANSFER_IN";
    const row = document.createElement("div");
    row.className = "tx-row";
    row.innerHTML = `
      <div class="tx-meta">
        <strong>${tx.type.replace("_", " ")} &bull; ${tx.note}</strong>
        <span class="tx-time">${tx.timestamp}</span>
      </div>
      <span class="tx-amt ${isCredit ? "plus" : "minus"}">${tx.amount > 0 ? (isCredit ? "+" : "-") + fmtRs(tx.amount) : "—"}</span>
    `;
    list.appendChild(row);
  });
}

function setMsg(id, text, ok) {
  const el = document.getElementById(id);
  el.textContent = text;
  el.className = `status-msg ${ok ? "ok" : "err"}`;
}

// Track focused input for on-screen keypad
document.querySelectorAll("input").forEach((inp) => {
  inp.addEventListener("focus", () => {
    activeInput = inp;
  });
});

document.getElementById("keypad").addEventListener("click", (e) => {
  const btn = e.target.closest(".key");
  if (!btn || !activeInput) return;
  const key = btn.dataset.key;
  if (key === "CLEAR") {
    activeInput.value = "";
  } else if (key === "BACK") {
    activeInput.value = activeInput.value.slice(0, -1);
  } else {
    const maxLen = activeInput.maxLength > 0 ? activeInput.maxLength : 12;
    if (activeInput.value.length < maxLen) {
      activeInput.value += key;
    }
  }
  activeInput.focus();
});

// Demo card quick-fill
document.querySelectorAll(".demo-card").forEach((card) => {
  card.addEventListener("click", () => {
    document.getElementById("accInput").value = card.dataset.acc;
    document.getElementById("pinInput").value = card.dataset.pin;
    document.getElementById("loginError").textContent = "";
  });
});

// Login
document.getElementById("loginBtn").addEventListener("click", () => {
  const accNo = Number(document.getElementById("accInput").value.trim());
  const pin = document.getElementById("pinInput").value.trim();
  const acc = accounts.find((a) => a.accountNumber === accNo);
  const errEl = document.getElementById("loginError");

  if (!acc) {
    errEl.textContent = "Account not found. Try 1001 or 1002.";
    return;
  }
  if (acc.pin !== pin) {
    errEl.textContent = "Incorrect PIN. Please try again.";
    return;
  }

  errEl.textContent = "";
  currentAccNo = acc.accountNumber;
  document.getElementById("cardLed").classList.add("active");
  renderDashboard();
  showView("dashboardView");
});

// Logout
document.getElementById("logoutBtn").addEventListener("click", () => {
  currentAccNo = null;
  document.getElementById("pinInput").value = "";
  document.getElementById("cardLed").classList.remove("active");
  showView("loginView");
});

// Navigation tiles & back buttons
document.querySelectorAll(".action-tile").forEach((tile) => {
  tile.addEventListener("click", () => {
    const panel = tile.dataset.panel;
    document.querySelectorAll(".status-msg").forEach((m) => (m.textContent = ""));
    if (panel === "statementPanel") renderStatement();
    showView(panel);
  });
});

document.querySelectorAll(".back-btn").forEach((btn) => {
  btn.addEventListener("click", () => {
    renderDashboard();
    showView(btn.dataset.back);
  });
});

// Withdraw helper
function handleWithdraw(amount, msgId) {
  const acc = currentAccount();
  if (!acc) return;
  resetDailyIfNeeded(acc);
  if (!(amount > 0)) return setMsg(msgId, "Enter a valid positive amount.", false);
  if (amount > acc.balance) return setMsg(msgId, "Insufficient balance.", false);
  if (acc.dailyWithdrawn + amount > DAILY_LIMIT) {
    return setMsg(msgId, `Exceeds daily limit (${fmtRs(DAILY_LIMIT)}).`, false);
  }
  acc.balance -= amount;
  acc.dailyWithdrawn += amount;
  recordTx(acc, "WITHDRAW", amount, "ATM Cash Withdrawal");
  saveAccounts();
  renderDashboard();
  flashDispenser(`DISPENSED ${fmtRs(amount)}`);
  setMsg(msgId, `Please take your cash: ${fmtRs(amount)}`, true);
}

document.querySelectorAll(".fc-btn").forEach((btn) => {
  btn.addEventListener("click", () => handleWithdraw(Number(btn.dataset.amount), "fastCashMsg"));
});

document.getElementById("withdrawSubmitBtn").addEventListener("click", () => {
  const input = document.getElementById("withdrawAmount");
  handleWithdraw(Number(input.value), "withdrawMsg");
  input.value = "";
});

document.getElementById("depositSubmitBtn").addEventListener("click", () => {
  const acc = currentAccount();
  const input = document.getElementById("depositAmount");
  const amt = Number(input.value);
  if (!(amt > 0)) return setMsg("depositMsg", "Enter a valid positive amount.", false);
  acc.balance += amt;
  recordTx(acc, "DEPOSIT", amt, "Cash Deposit");
  saveAccounts();
  renderDashboard();
  input.value = "";
  setMsg("depositMsg", `Deposited ${fmtRs(amt)} successfully.`, true);
});

document.getElementById("transferSubmitBtn").addEventListener("click", () => {
  const acc = currentAccount();
  const targetNo = Number(document.getElementById("transferAcc").value.trim());
  const amt = Number(document.getElementById("transferAmount").value);
  const target = accounts.find((a) => a.accountNumber === targetNo);

  if (!target) return setMsg("transferMsg", "Recipient account not found.", false);
  if (target.accountNumber === acc.accountNumber) return setMsg("transferMsg", "Cannot transfer to your own account.", false);
  if (!(amt > 0)) return setMsg("transferMsg", "Enter a valid positive amount.", false);
  if (amt > acc.balance) return setMsg("transferMsg", "Insufficient balance for transfer.", false);

  acc.balance -= amt;
  target.balance += amt;
  recordTx(acc, "TRANSFER_OUT", amt, `To Acc #${target.accountNumber}`);
  target.history.unshift({ timestamp: nowTimestamp(), type: "TRANSFER_IN", amount: amt, note: `From Acc #${acc.accountNumber}` });
  saveAccounts();
  renderDashboard();
  document.getElementById("transferAcc").value = "";
  document.getElementById("transferAmount").value = "";
  setMsg("transferMsg", `Transferred ${fmtRs(amt)} to ${target.holderName}.`, true);
});

document.getElementById("pinSubmitBtn").addEventListener("click", () => {
  const acc = currentAccount();
  const oldPin = document.getElementById("oldPinInput").value.trim();
  const newPin = document.getElementById("newPinInput").value.trim();
  if (acc.pin !== oldPin) return setMsg("pinMsg", "Current PIN is incorrect.", false);
  if (!/^\d{4}$/.test(newPin)) return setMsg("pinMsg", "New PIN must be exactly 4 digits.", false);
  acc.pin = newPin;
  recordTx(acc, "PIN_CHANGE", 0, "PIN Updated");
  saveAccounts();
  document.getElementById("oldPinInput").value = "";
  document.getElementById("newPinInput").value = "";
  setMsg("pinMsg", "PIN updated successfully!", true);
});

document.getElementById("resetDemoBtn").addEventListener("click", () => {
  accounts = defaultAccounts();
  saveAccounts();
  currentAccNo = null;
  document.getElementById("cardLed").classList.remove("active");
  document.getElementById("receiptContent").textContent = "Demo accounts reset.";
  showView("loginView");
});

document.getElementById("printReceiptBtn").addEventListener("click", () => {
  window.print();
});
