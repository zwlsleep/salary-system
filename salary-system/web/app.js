"use strict";

const state = {
  month: 0,
  months: [],
  records: [],
  stats: {
    active: 0,
    gross: 0,
    deduct: 0,
    net: 0,
    tax: 0,
    departments: [],
    deductions: [],
    buckets: [],
  },
  dirty: false,
  selectedId: null,
  query: "",
  showDeleted: false,
  compareResult: null,
  editingId: null,
};

let pendingRequests = 0;

const $ = (id) => document.getElementById(id);

function setLoading(delta) {
  pendingRequests = Math.max(0, pendingRequests + delta);
  document.body.classList.toggle("is-loading", pendingRequests > 0);
}

function escapeHtml(value) {
  return String(value ?? "").replace(/[&<>"']/g, (ch) => ({
    "&": "&amp;",
    "<": "&lt;",
    ">": "&gt;",
    '"': "&quot;",
    "'": "&#39;",
  }[ch]));
}

function amount(value) {
  const number = Number(value);
  if (value === null || value === undefined || !Number.isFinite(number)) return "—";
  return number.toLocaleString("zh-CN", {
    minimumFractionDigits: 2,
    maximumFractionDigits: 2,
  });
}

function money(value) {
  const text = amount(value);
  return text === "—" ? text : `¥ ${text}`;
}

function formatYm(ym) {
  const value = Number(ym);
  const year = Math.floor(value / 100);
  const month = value % 100;
  return `${year} 年 ${String(month).padStart(2, "0")} 月`;
}

function setFooter(text) {
  $("footerStatus").textContent = text;
}

function showToast(message, type = "info") {
  const stack = $("toastStack");
  const icons = { success: "✓", error: "!", info: "i" };
  const toast = document.createElement("div");
  toast.className = `toast toast-${type}`;
  toast.innerHTML = `<span class="toast-icon">${icons[type] || "i"}</span><span>${escapeHtml(message)}</span>`;
  stack.appendChild(toast);
  setTimeout(() => {
    toast.classList.add("is-leaving");
    setTimeout(() => toast.remove(), 220);
  }, 3400);
}

async function api(path, options = {}) {
  setLoading(1);
  try {
    let response;
    try {
      response = await fetch(path, {
        ...options,
        headers: {
          "Content-Type": "application/json",
          ...(options.headers || {}),
        },
      });
    } catch (networkError) {
      throw new Error("无法连接本地服务，请确认 salary-web 仍在运行。");
    }
    const text = await response.text();
    let data = null;
    try {
      data = text ? JSON.parse(text) : null;
    } catch (parseError) {
      data = null;
    }
    if (!response.ok) {
      throw new Error(data && data.error ? data.error : `请求失败（${response.status}）`);
    }
    return data;
  } finally {
    setLoading(-1);
  }
}

/* ==================== 状态渲染 ==================== */

function applyState(data) {
  state.month = Number(data.month) || 0;
  state.months = Array.isArray(data.months) ? data.months : [];
  state.records = Array.isArray(data.records) ? data.records : [];
  state.stats = data.stats || state.stats;
  state.dirty = Boolean(data.dirty);
  if (state.selectedId !== null && !state.records.some((r) => r.emp_id === state.selectedId)) {
    state.selectedId = null;
  }
  state.compareResult = null;
  renderAll();
}

function renderAll() {
  renderMonthList();
  renderHeader();
  renderStatsCards();
  renderRecords();
  renderStatsPanel();
  renderCompareControls();
  renderCompareResult();
}

function renderMonthList() {
  const list = $("monthList");
  $("monthCount").textContent = String(state.months.length);
  if (!state.months.length) {
    list.innerHTML = '<div class="month-empty">还没有月份档案<br>点击下方按钮新建</div>';
    return;
  }
  const months = [...state.months].sort((a, b) => b - a);
  list.innerHTML = months.map((ym) => {
    const year = Math.floor(ym / 100);
    const month = ym % 100;
    const active = ym === state.month;
    return `<button class="month-item${active ? " is-active" : ""}" data-month="${ym}" type="button">
      <span class="month-main">${String(month).padStart(2, "0")} 月</span>
      <span class="month-year">${year} 年</span>
      <span class="month-check" aria-hidden="true">✓</span>
    </button>`;
  }).join("");
  const activeItem = list.querySelector(".month-item.is-active");
  if (activeItem && window.matchMedia("(max-width: 1024px)").matches) {
    activeItem.scrollIntoView({ block: "nearest", inline: "nearest" });
  }
}

function renderHeader() {
  const hasMonth = state.month > 0;
  $("currentMonthTitle").textContent = hasMonth ? formatYm(state.month) : "未选择月份";
  const badge = $("saveBadge");
  badge.classList.remove("badge-idle", "badge-saved", "badge-warn");
  if (!hasMonth) {
    badge.textContent = "● 未打开档案";
    badge.classList.add("badge-idle");
  } else if (state.dirty) {
    badge.textContent = "● 未保存";
    badge.classList.add("badge-warn");
  } else {
    badge.textContent = "● 已保存";
    badge.classList.add("badge-saved");
  }
  $("saveBtn").disabled = !hasMonth;
  $("addBtn").disabled = !hasMonth;
  $("exportSummary").disabled = !hasMonth;
  $("exportPayslip").disabled = !hasMonth;
  $("sortBtn").disabled = !hasMonth || state.records.length === 0;
}

function renderStatsCards() {
  const stats = state.stats || {};
  const hasMonth = state.month > 0;
  const active = Number(stats.active) || 0;
  const gross = Number(stats.gross) || 0;
  const deduct = Number(stats.deduct) || 0;
  const net = Number(stats.net) || 0;
  const deleted = state.records.filter((r) => r.deleted).length;

  $("statActive").textContent = hasMonth ? String(active) : "—";
  $("subActive").textContent = hasMonth
    ? (deleted > 0 ? `记录总数 ${state.records.length} · 已删除 ${deleted}` : `记录总数 ${state.records.length}`)
    : "尚未打开月份";

  $("statGross").textContent = hasMonth ? money(gross) : "—";
  $("subGross").textContent = hasMonth && active > 0 ? `人均 ${money(gross / active)}` : "本月有效记录";

  $("statDeduct").textContent = hasMonth ? money(deduct) : "—";
  $("subDeduct").textContent = hasMonth && gross > 0
    ? `占应发 ${((deduct / gross) * 100).toFixed(1)}%`
    : "五险一金与个税";

  $("statNet").textContent = hasMonth ? money(net) : "—";
  $("subNet").textContent = hasMonth && gross > 0
    ? `实发率 ${((net / gross) * 100).toFixed(1)}%`
    : "本月实发金额";

  $("statTax").textContent = hasMonth ? money(stats.tax) : "—";
  $("subTax").textContent = hasMonth && active > 0 ? "有效记录累计" : "累计预扣个税";
}

function filteredRecords() {
  const query = state.query.trim().toLowerCase();
  return state.records.filter((record) => {
    if (record.deleted && !state.showDeleted) return false;
    if (!query) return true;
    return [record.id, record.name, record.dept, record.title, record.remark]
      .some((value) => String(value || "").toLowerCase().includes(query));
  });
}

function renderRecords() {
  const body = $("recordsBody");
  const table = $("recordsTable");
  const empty = $("recordsEmpty");
  const hasMonth = state.month > 0;
  const all = state.records;
  const visible = hasMonth ? filteredRecords() : [];

  if (state.selectedId !== null && !visible.some((r) => r.emp_id === state.selectedId)) {
    state.selectedId = null;
  }

  if (!hasMonth) {
    table.classList.add("hidden");
    body.innerHTML = "";
    empty.classList.remove("hidden");
    empty.innerHTML = `<div class="empty-icon">¥</div><strong>尚未打开月份档案</strong>请从左侧选择已有月份，或点击「新建 / 打开月份」开始。`;
  } else if (!all.length) {
    table.classList.add("hidden");
    body.innerHTML = "";
    empty.classList.remove("hidden");
    empty.innerHTML = `<div class="empty-icon">＋</div><strong>当前月份暂无职工记录</strong>点击「新增职工」录入第一条工资记录。`;
  } else if (!visible.length) {
    table.classList.add("hidden");
    body.innerHTML = "";
    empty.classList.remove("hidden");
    const allDeleted = all.every((record) => record.deleted);
    if (allDeleted && !state.showDeleted && !state.query.trim()) {
      empty.innerHTML = `<div class="empty-icon">⌫</div><strong>当前月份暂无有效记录</strong>所有记录均已逻辑删除，勾选「显示已删除」可查看并恢复。`;
    } else {
      empty.innerHTML = `<div class="empty-icon">⌕</div><strong>没有符合条件的记录</strong>调整搜索关键词或勾选「显示已删除」后再试。`;
    }
  } else {
    table.classList.remove("hidden");
    empty.classList.add("hidden");
    body.innerHTML = visible.map((record) => {
      const selected = record.emp_id === state.selectedId;
      const classes = [record.deleted ? "is-deleted" : "", selected ? "is-selected" : ""]
        .filter(Boolean).join(" ");
      const status = record.deleted
        ? '<span class="chip chip-deleted">已删除</span>'
        : '<span class="chip chip-active">有效</span>';
      return `<tr data-id="${record.emp_id}" class="${classes}" tabindex="0">
        <td class="id-cell">${escapeHtml(record.id)}</td>
        <td class="name-cell">${escapeHtml(record.name)}</td>
        <td>${escapeHtml(record.dept)}</td>
        <td>${escapeHtml(record.title)}</td>
        <td class="num money-cell">${amount(record.gross)}</td>
        <td class="num money-cell">${amount(record.house_fund)}</td>
        <td class="num money-cell">${amount(record.pension)}</td>
        <td class="num money-cell">${amount(record.medical)}</td>
        <td class="num money-cell">${amount(record.unemp)}</td>
        <td class="num money-cell">${amount(record.tax)}</td>
        <td class="num money-cell">${amount(record.total_deduct)}</td>
        <td class="num money-cell net-cell">${amount(record.net)}</td>
        <td>${status}</td>
      </tr>`;
    }).join("");
  }

  if (!hasMonth) $("recordCount").textContent = "共 0 条";
  else if (visible.length !== all.length) $("recordCount").textContent = `显示 ${visible.length} / ${all.length} 条`;
  else $("recordCount").textContent = `共 ${all.length} 条`;

  updateSelectionUI();
}

function updateSelectionUI() {
  const selected = state.records.find((r) => r.emp_id === state.selectedId) || null;
  $("editBtn").disabled = !selected || selected.deleted;
  $("deleteBtn").disabled = !selected;
  $("deleteBtn").textContent = selected && selected.deleted ? "恢复 / 永久删除" : "删除记录";
}

function selectRecord(id) {
  state.selectedId = id;
  document.querySelectorAll("#recordsBody tr[data-id]").forEach((row) => {
    row.classList.toggle("is-selected", Number(row.dataset.id) === id);
  });
  updateSelectionUI();
}

function renderStatsPanel() {
  const stats = state.stats || {};
  const departments = Array.isArray(stats.departments) ? stats.departments : [];
  const deptBody = $("deptBody");
  const deptTable = $("deptTable");
  const deptEmpty = $("deptEmpty");

  if (!departments.length) {
    deptTable.classList.add("hidden");
    deptEmpty.classList.remove("hidden");
  } else {
    deptTable.classList.remove("hidden");
    deptEmpty.classList.add("hidden");
    deptBody.innerHTML = departments.map((dept) => `<tr>
      <td class="name-cell">${escapeHtml(dept.dept)}</td>
      <td class="num">${Number(dept.count) || 0}</td>
      <td class="num money-cell">${amount(dept.avg_gross)}</td>
      <td class="num money-cell">${amount(dept.avg_net)}</td>
    </tr>`).join("");
  }

  renderBars($("deductionList"), (stats.deductions || []).map((item) => ({
    label: item.label,
    valueText: `¥ ${amount(item.amount)}`,
    magnitude: Math.max(0, Number(item.amount) || 0),
    tooltip: `${item.label}：${money(item.amount)}`,
  })));

  renderBars($("bucketList"), (stats.buckets || []).map((bucket) => {
    const percent = Math.max(0, Math.min(100, Number(bucket.percent) || 0));
    const count = Number(bucket.count) || 0;
    return {
      label: bucket.label,
      valueText: `${count} 人 · ${percent.toFixed(2)}%`,
      magnitude: percent,
      tooltip: `${bucket.label}：${count} 人，占 ${percent.toFixed(2)}%`,
    };
  }));
}

function renderBars(container, items) {
  if (!items.length) {
    container.innerHTML = '<div class="empty-state small">暂无数据</div>';
    return;
  }
  const max = Math.max(...items.map((item) => item.magnitude), 0);
  container.innerHTML = items.map((item) => {
    const width = max > 0 ? Math.max(0, Math.min(100, (item.magnitude / max) * 100)) : 0;
    return `<div class="bar-row" title="${escapeHtml(item.tooltip)}">
      <div class="bar-head">
        <span class="bar-label">${escapeHtml(item.label)}</span>
        <span class="bar-value">${escapeHtml(item.valueText)}</span>
      </div>
      <div class="bar-track" role="img" aria-label="${escapeHtml(item.tooltip)}">
        <div class="bar-fill" style="width: ${width.toFixed(2)}%"></div>
      </div>
    </div>`;
  }).join("");
}

function renderCompareControls() {
  const select = $("compareSelect");
  const button = $("compareBtn");
  const hasMonth = state.month > 0;
  const options = state.months.filter((ym) => ym !== state.month).sort((a, b) => b - a);
  if (!hasMonth) {
    select.innerHTML = '<option value="">请先打开月份</option>';
    select.disabled = true;
    button.disabled = true;
    return;
  }
  if (!options.length) {
    select.innerHTML = '<option value="">暂无其他月份档案</option>';
    select.disabled = true;
    button.disabled = true;
    return;
  }
  const previous = select.value;
  select.innerHTML = options.map((ym) => `<option value="${ym}">${formatYm(ym)}</option>`).join("");
  select.disabled = false;
  if (options.some((ym) => String(ym) === previous)) select.value = previous;
  else select.value = String(options[0]);
  button.disabled = false;
}

function renderCompareResult() {
  const table = $("compareTable");
  const body = $("compareBody");
  const empty = $("compareEmpty");
  const info = $("compareInfo");
  const result = state.compareResult;

  if (!result) {
    table.classList.add("hidden");
    empty.classList.remove("hidden");
    empty.textContent = state.month
      ? "选择另一个月份后点击「开始对比」。"
      : "请先打开一个月份档案。";
    info.textContent = "选择另一个已有月份，查看应发与实发差异。";
    body.innerHTML = "";
    return;
  }

  info.textContent = result.summary || "跨月对比结果";
  const rows = Array.isArray(result.rows) ? result.rows : [];
  if (!rows.length) {
    table.classList.add("hidden");
    empty.classList.remove("hidden");
    empty.textContent = "没有可对比的有效记录。";
    body.innerHTML = "";
    return;
  }
  table.classList.remove("hidden");
  empty.classList.add("hidden");
  body.innerHTML = rows.map((row) => {
    const note = row.only_month ? `仅在 ${formatYm(row.only_month)}` : "";
    return `<tr>
      <td class="id-cell">${escapeHtml(row.id)}</td>
      <td class="name-cell">${escapeHtml(row.name)}</td>
      <td class="num money-cell">${row.early_gross === null ? '<span class="muted">—</span>' : amount(row.early_gross)}</td>
      <td class="num money-cell">${row.late_gross === null ? '<span class="muted">—</span>' : amount(row.late_gross)}</td>
      <td class="num">${diffCell(row.gross_diff)}</td>
      <td class="num money-cell">${row.early_net === null ? '<span class="muted">—</span>' : amount(row.early_net)}</td>
      <td class="num money-cell">${row.late_net === null ? '<span class="muted">—</span>' : amount(row.late_net)}</td>
      <td class="num">${diffCell(row.net_diff)}</td>
      <td class="muted">${note || "—"}</td>
    </tr>`;
  }).join("");
}

function diffCell(value) {
  if (value === null || value === undefined) return '<span class="muted">—</span>';
  const number = Number(value);
  if (!Number.isFinite(number)) return '<span class="muted">—</span>';
  if (Math.abs(number) < 0.005) return '<span class="diff diff-flat">0.00</span>';
  if (number > 0) return `<span class="diff diff-up">▲ +${amount(number)}</span>`;
  return `<span class="diff diff-down">▼ -${amount(Math.abs(number))}</span>`;
}

/* ==================== 通用弹窗 ==================== */

function openDialog({ title, body, actions = [], onClose = null }) {
  $("dialogTitle").textContent = title;
  $("dialogBody").innerHTML = body;
  const actionBar = $("dialogActions");
  actionBar.innerHTML = "";
  actions.forEach((action) => {
    const button = document.createElement("button");
    button.type = "button";
    button.className = action.className || "btn btn-soft";
    button.textContent = action.label;
    if (action.id) button.id = action.id;
    button.addEventListener("click", async () => {
      if (button.disabled) return;
      if (!action.onClick) {
        closeDialog();
        return;
      }
      button.disabled = true;
      try {
        const result = await action.onClick(button);
        if (result !== false) closeDialog();
      } catch (error) {
        showToast(error.message || "操作失败。", "error");
      } finally {
        button.disabled = false;
      }
    });
    actionBar.appendChild(button);
  });
  const bodyInput = $("dialogBody").querySelector("input, select, textarea");
  $("dialogModal").classList.remove("hidden");
  state.dialogOnClose = onClose;
  requestAnimationFrame(() => {
    if (bodyInput) bodyInput.focus();
  });
}

function closeDialog() {
  if ($("dialogModal").classList.contains("hidden")) return;
  $("dialogModal").classList.add("hidden");
  $("dialogBody").innerHTML = "";
  $("dialogActions").innerHTML = "";
  const callback = state.dialogOnClose;
  state.dialogOnClose = null;
  if (typeof callback === "function") callback();
}

/* ==================== 职工增改弹窗 ==================== */

function openRecordModal(mode, record) {
  const editing = mode === "edit" && record;
  state.editingId = editing ? record.emp_id : null;
  $("recordModalTitle").textContent = editing ? "修改职工" : "新增职工";
  $("recordModalKicker").textContent = editing ? `正在编辑 ${record.id}` : "职工档案";
  $("fId").disabled = Boolean(editing);
  $("fId").value = editing ? record.id : "";
  $("fName").value = editing ? record.name : "";
  $("fDept").value = editing ? record.dept : "";
  $("fTitle").value = editing ? record.title : "";
  $("fBase").value = editing ? Number(record.base_pay).toFixed(2) : "0.00";
  $("fPost").value = editing ? Number(record.post_allow).toFixed(2) : "0.00";
  $("fOther").value = editing ? Number(record.other_allow).toFixed(2) : "0.00";
  $("fBonus").value = editing ? Number(record.bonus).toFixed(2) : "0.00";
  $("fRemark").value = editing ? record.remark : "";
  $("formError").classList.add("hidden");
  $("formError").textContent = "";
  $("recordSubmit").disabled = false;
  $("recordSubmit").textContent = editing ? "保存修改" : "确定保存";
  $("recordModal").classList.remove("hidden");
  requestAnimationFrame(() => {
    (editing ? $("fName") : $("fId")).focus();
  });
}

function closeRecordModal() {
  if ($("recordModal").classList.contains("hidden")) return;
  $("recordModal").classList.add("hidden");
  state.editingId = null;
}

function showFormError(message) {
  const box = $("formError");
  box.textContent = message;
  box.classList.remove("hidden");
  box.scrollIntoView({ block: "nearest" });
}

function validateRecordForm(payload, creating) {
  if (creating) {
    if (!/^[1-9]\d{5}$/.test(payload.emp_id)) {
      return "编号必须是 6 位数字（首位不能为 0，范围 100000～999999）。";
    }
  }
  if (!payload.name) return "姓名不能为空。";
  if (!payload.dept) return "部门不能为空。";
  if (!payload.title) return "职务不能为空。";
  const moneyFields = [
    ["base_pay", "基本工资"],
    ["post_allow", "岗位津贴"],
    ["other_allow", "其他补贴"],
    ["bonus", "奖金"],
  ];
  for (const [key, label] of moneyFields) {
    const text = payload[key];
    if (text === "" || !/^\d+(\.\d+)?$/.test(text)) {
      return `${label}无效，请输入 0～100000000 的金额。`;
    }
    const value = Number(text);
    if (!Number.isFinite(value) || value < 0 || value > 100000000) {
      return `${label}无效，请输入 0～100000000 的金额。`;
    }
  }
  return "";
}

async function submitRecordForm(event) {
  event.preventDefault();
  const creating = state.editingId === null;
  const payload = {
    emp_id: $("fId").value.trim(),
    name: $("fName").value.trim(),
    dept: $("fDept").value.trim(),
    title: $("fTitle").value.trim(),
    base_pay: $("fBase").value.trim(),
    post_allow: $("fPost").value.trim(),
    other_allow: $("fOther").value.trim(),
    bonus: $("fBonus").value.trim(),
    remark: $("fRemark").value.trim(),
  };
  const problem = validateRecordForm(payload, creating);
  if (problem) {
    showFormError(problem);
    return;
  }
  const submit = $("recordSubmit");
  if (submit.disabled) return;
  submit.disabled = true;
  $("formError").classList.add("hidden");
  const originalLabel = submit.textContent;
  submit.textContent = "保存中…";
  try {
    const data = creating
      ? await api("/api/records", { method: "POST", body: JSON.stringify(payload) })
      : await api(`/api/records/${state.editingId}`, { method: "PUT", body: JSON.stringify(payload) });
    const targetId = creating ? Number(payload.emp_id) : state.editingId;
    closeRecordModal();
    state.selectedId = targetId;
    applyState(data);
    const message = creating
      ? `已新增职工 ${payload.emp_id} ${payload.name}。`
      : `已修改职工 ${payload.emp_id} ${payload.name}。`;
    setFooter(message);
    showToast(message, "success");
  } catch (error) {
    showFormError(error.message || "保存失败。");
  } finally {
    if (!$("recordModal").classList.contains("hidden")) {
      submit.disabled = false;
      submit.textContent = originalLabel;
    }
  }
}

/* ==================== 删除、恢复与永久删除 ==================== */

function openLogicalDelete(record) {
  openDialog({
    title: "逻辑删除",
    body: `<p>确认逻辑删除以下职工记录？</p>
      <div class="delete-summary">
        <strong>${escapeHtml(record.name)}（${escapeHtml(record.id)}）</strong>
        <span>${escapeHtml(record.dept)} · ${escapeHtml(record.title)} · 实发 ${money(record.net)}</span>
      </div>
      <p>逻辑删除后可在「显示已删除」中查看并恢复。</p>`,
    actions: [
      { label: "取消", className: "btn btn-soft" },
      {
        label: "确认删除",
        className: "btn btn-danger",
        onClick: async () => {
          const data = await api(`/api/records/${record.emp_id}/delete`, { method: "POST" });
          applyState(data);
          setFooter(`已逻辑删除职工 ${record.id} ${record.name}。`);
          showToast("已逻辑删除该职工，可在「显示已删除」中恢复。", "success");
        },
      },
    ],
  });
}

function openDeletedActions(record) {
  openDialog({
    title: "已删除记录操作",
    body: `<div class="delete-summary">
        <strong>${escapeHtml(record.name)}（${escapeHtml(record.id)}）</strong>
        <span>${escapeHtml(record.dept)} · ${escapeHtml(record.title)} · 原实发 ${money(record.net)}</span>
      </div>
      <p>请选择恢复记录，或永久删除（永久删除后无法恢复）。</p>`,
    actions: [
      { label: "取消", className: "btn btn-soft" },
      {
        label: "恢复",
        className: "btn btn-primary",
        onClick: async () => {
          const data = await api(`/api/records/${record.emp_id}/restore`, { method: "POST" });
          state.selectedId = record.emp_id;
          applyState(data);
          setFooter(`已恢复职工 ${record.id} ${record.name}。`);
          showToast("已恢复该职工为有效记录。", "success");
        },
      },
      {
        label: "永久删除",
        className: "btn btn-danger",
        onClick: () => {
          setTimeout(() => openPermanentDelete(record), 0);
        },
      },
    ],
  });
}

function openPermanentDelete(record) {
  openDialog({
    title: "永久删除",
    body: `<p>即将永久删除以下职工记录，<strong>删除后无法恢复</strong>：</p>
      <div class="delete-summary">
        <strong>${escapeHtml(record.name)}（${escapeHtml(record.id)}）</strong>
        <span>${escapeHtml(record.dept)} · ${escapeHtml(record.title)}</span>
      </div>
      <p>确认继续？</p>`,
    actions: [
      { label: "取消", className: "btn btn-soft" },
      {
        label: "确认永久删除",
        className: "btn btn-danger",
        onClick: async () => {
          const data = await api(`/api/records/${record.emp_id}`, { method: "DELETE" });
          state.selectedId = null;
          applyState(data);
          setFooter(`已永久删除职工 ${record.id} ${record.name}。`);
          showToast("已永久删除该职工记录。", "success");
        },
      },
    ],
  });
}

/* ==================== 月份与文件操作 ==================== */

function resetEmployeeFilters() {
  state.query = "";
  state.showDeleted = false;
  $("searchInput").value = "";
  $("showDeleted").checked = false;
}

async function switchMonth(ym) {
  if (!ym || ym === state.month) return;
  try {
    const data = await api(`/api/state?month=${encodeURIComponent(ym)}`);
    resetEmployeeFilters();
    state.selectedId = null;
    applyState(data);
    setFooter(`已打开 ${formatYm(ym)} 档案。`);
  } catch (error) {
    showToast(error.message || "切换月份失败。", "error");
    setFooter("切换月份失败，仍保留当前档案。");
  }
}

function openNewMonthDialog() {
  const now = new Date();
  const defaultYear = now.getFullYear();
  const defaultMonth = now.getMonth() + 1;
  openDialog({
    title: "新建或打开月份",
    body: `<p>选择要打开或新建的年月。若档案不存在将新建空档案；已存在则直接打开。</p>
      <div class="dialog-form">
        <div class="dialog-form-row">
          <label class="field"><span>年份</span><input id="newYear" type="number" min="1900" max="9999" value="${defaultYear}" inputmode="numeric"></label>
          <label class="field"><span>月份</span><input id="newMonth" type="number" min="1" max="12" value="${defaultMonth}" inputmode="numeric"></label>
        </div>
      </div>
      <div class="form-error hidden" id="newMonthError"></div>`,
    actions: [
      { label: "取消", className: "btn btn-soft" },
      {
        label: "确定",
        className: "btn btn-primary",
        onClick: async () => {
          const yearText = $("newYear").value.trim();
          const monthText = $("newMonth").value.trim();
          const year = Number(yearText);
          const month = Number(monthText);
          const errorBox = $("newMonthError");
          errorBox.classList.add("hidden");
          if (!/^\d+$/.test(yearText) || year < 1900 || year > 9999) {
            errorBox.textContent = "年份必须在 1900～9999 之间。";
            errorBox.classList.remove("hidden");
            return false;
          }
          if (!/^\d+$/.test(monthText) || month < 1 || month > 12) {
            errorBox.textContent = "月份必须在 1～12 之间。";
            errorBox.classList.remove("hidden");
            return false;
          }
          try {
            const data = await api("/api/months", {
              method: "POST",
              body: JSON.stringify({ year, month }),
            });
            resetEmployeeFilters();
            state.selectedId = null;
            applyState(data);
            const label = formatYm(year * 100 + month);
            setFooter(`已打开 ${label} 档案。`);
            showToast(`已打开 ${label} 档案。`, "success");
            return true;
          } catch (error) {
            errorBox.textContent = error.message || "操作失败。";
            errorBox.classList.remove("hidden");
            return false;
          }
        },
      },
    ],
  });
}

async function saveCurrentMonth() {
  if (!state.month) return;
  try {
    const data = await api("/api/save", { method: "POST" });
    applyState(data);
    const message = `已保存到 ${formatYm(state.month)} 档案。`;
    setFooter(message);
    showToast(message, "success");
  } catch (error) {
    showToast(error.message || "保存失败。", "error");
  }
}

async function applySort() {
  if (!state.month) return;
  const field = Number($("sortField").value);
  const descending = $("sortDir").value === "desc";
  try {
    const data = await api("/api/sort", {
      method: "POST",
      body: JSON.stringify({ field, descending }),
    });
    applyState(data);
    const message = "已按要求排序并写入当前月份档案。";
    setFooter(message);
    showToast(message, "success");
  } catch (error) {
    showToast(error.message || "排序失败。", "error");
  }
}

async function exportReport(type) {
  if (!state.month) return;
  setLoading(1);
  try {
    let response;
    try {
      response = await fetch(`/api/export?type=${encodeURIComponent(type)}`);
    } catch (networkError) {
      throw new Error("无法连接本地服务，请确认 salary-web 仍在运行。");
    }
    if (!response.ok) {
      let message = "导出失败。";
      try {
        const data = await response.json();
        if (data && data.error) message = data.error;
      } catch (parseError) {}
      throw new Error(message);
    }
    const blob = await response.blob();
    const disposition = response.headers.get("Content-Disposition") || "";
    const match = /filename="([^"]+)"/.exec(disposition);
    const filename = match ? match[1] : `salary_${state.month}_${type}.txt`;
    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");
    link.href = url;
    link.download = filename;
    document.body.appendChild(link);
    link.click();
    link.remove();
    URL.revokeObjectURL(url);
    const label = type === "payslip" ? "工资条" : "汇总报表";
    const message = `已导出${label}：${filename}`;
    setFooter(message);
    showToast(message, "success");
  } catch (error) {
    showToast(error.message || "导出失败。", "error");
  } finally {
    setLoading(-1);
  }
}

/* ==================== 跨月对比 ==================== */

async function runCompare() {
  if (!state.month) {
    showToast("请先打开一个月份档案。", "info");
    return;
  }
  const other = $("compareSelect").value;
  if (!other) {
    showToast("请选择另一个已有月份进行对比。", "info");
    return;
  }
  $("compareBtn").disabled = true;
  try {
    const data = await api(`/api/compare?other=${encodeURIComponent(other)}`);
    state.compareResult = data;
    renderCompareResult();
    setFooter(`已生成 ${formatYm(data.current)} 与 ${formatYm(data.other)} 的跨月对比。`);
  } catch (error) {
    showToast(error.message || "跨月对比失败。", "error");
  } finally {
    $("compareBtn").disabled = false;
  }
}

/* ==================== 主题与帮助 ==================== */

function updateThemeButton() {
  const dark = document.documentElement.dataset.theme === "dark";
  $("themeToggle").textContent = dark ? "☀️ 浅色" : "🌙 深色";
}

function toggleTheme() {
  const next = document.documentElement.dataset.theme === "dark" ? "light" : "dark";
  document.documentElement.dataset.theme = next;
  try {
    localStorage.setItem("salary-theme", next);
  } catch (error) {}
  updateThemeButton();
}

function openHelpDialog() {
  openDialog({
    title: "使用说明",
    body: `<ul class="help-list">
      <li>左侧选择月份档案，或点击「新建 / 打开月份」创建空档案；档案保存在 <code>sal_YYYYMM.dat</code>。</li>
      <li>职工管理中可搜索、筛选已删除记录，支持新增、修改、逻辑删除、恢复和永久删除。</li>
      <li>每次增删改和排序确认后立即写入当前月份档案；双击有效记录可快速修改。</li>
      <li>统计分析只统计有效记录；跨月对比以较早月份在左，差值 = 较晚月份 - 较早月份。</li>
      <li>汇总报表和工资条可导出为 UTF-8 文本文件；命令行版仍可通过 <code>make</code> 或 <code>./build.sh</code> 构建运行。</li>
      <li>本页面通过本机回环地址访问，服务仅监听 <code>127.0.0.1</code>，不会将工资数据发送到外部网络。</li>
    </ul>`,
    actions: [{ label: "知道了", className: "btn btn-primary" }],
  });
}

/* ==================== 事件绑定与初始化 ==================== */

function bindEvents() {
  $("themeToggle").addEventListener("click", toggleTheme);
  $("helpBtn").addEventListener("click", openHelpDialog);
  $("saveBtn").addEventListener("click", saveCurrentMonth);
  $("newMonthBtn").addEventListener("click", openNewMonthDialog);
  $("addBtn").addEventListener("click", () => openRecordModal("add", null));
  $("editBtn").addEventListener("click", () => {
    const record = state.records.find((r) => r.emp_id === state.selectedId);
    if (record && !record.deleted) openRecordModal("edit", record);
  });
  $("deleteBtn").addEventListener("click", () => {
    const record = state.records.find((r) => r.emp_id === state.selectedId);
    if (!record) return;
    if (record.deleted) openDeletedActions(record);
    else openLogicalDelete(record);
  });
  $("sortBtn").addEventListener("click", applySort);
  $("exportSummary").addEventListener("click", () => exportReport("summary"));
  $("exportPayslip").addEventListener("click", () => exportReport("payslip"));
  $("compareBtn").addEventListener("click", runCompare);
  $("compareSelect").addEventListener("change", () => {
    state.compareResult = null;
    renderCompareResult();
  });

  $("monthList").addEventListener("click", (event) => {
    const item = event.target.closest(".month-item");
    if (item) switchMonth(Number(item.dataset.month));
  });

  $("searchInput").addEventListener("input", (event) => {
    state.query = event.target.value;
    renderRecords();
  });
  $("showDeleted").addEventListener("change", (event) => {
    state.showDeleted = event.target.checked;
    renderRecords();
  });
  $("clearFilter").addEventListener("click", () => {
    resetEmployeeFilters();
    renderRecords();
    setFooter("已清空筛选条件。");
  });

  $("recordsBody").addEventListener("click", (event) => {
    const row = event.target.closest("tr[data-id]");
    if (row) selectRecord(Number(row.dataset.id));
  });
  $("recordsBody").addEventListener("dblclick", (event) => {
    const row = event.target.closest("tr[data-id]");
    if (!row) return;
    const record = state.records.find((r) => r.emp_id === Number(row.dataset.id));
    if (!record) return;
    if (record.deleted) openDeletedActions(record);
    else openRecordModal("edit", record);
  });
  $("recordsBody").addEventListener("keydown", (event) => {
    const row = event.target.closest("tr[data-id]");
    if (!row) return;
    if (event.key === "Enter") {
      event.preventDefault();
      const record = state.records.find((r) => r.emp_id === Number(row.dataset.id));
      if (record && !record.deleted) openRecordModal("edit", record);
      else if (record) openDeletedActions(record);
    }
  });

  document.querySelectorAll(".tab").forEach((tab) => {
    tab.addEventListener("click", () => {
      document.querySelectorAll(".tab").forEach((item) => {
        const active = item === tab;
        item.classList.toggle("is-active", active);
        item.setAttribute("aria-selected", active ? "true" : "false");
      });
      document.querySelectorAll(".tab-panel").forEach((panel) => {
        panel.classList.toggle("is-active", panel.id === `tab-${tab.dataset.tab}`);
      });
    });
  });

  $("recordModalClose").addEventListener("click", closeRecordModal);
  $("recordCancel").addEventListener("click", closeRecordModal);
  $("recordModal").addEventListener("click", (event) => {
    if (event.target === $("recordModal")) closeRecordModal();
  });
  $("recordForm").addEventListener("submit", submitRecordForm);
  $("recordForm").addEventListener("input", () => {
    $("formError").classList.add("hidden");
  });

  $("dialogClose").addEventListener("click", closeDialog);
  $("dialogModal").addEventListener("click", (event) => {
    if (event.target === $("dialogModal")) closeDialog();
  });
  $("dialogBody").addEventListener("keydown", (event) => {
    if (event.key === "Enter" && event.target && event.target.tagName === "INPUT") {
      event.preventDefault();
      const buttons = $("dialogActions").querySelectorAll("button");
      if (buttons.length > 0) buttons[buttons.length - 1].click();
    }
  });

  document.addEventListener("keydown", (event) => {
    if (event.key !== "Escape") return;
    if (!$("recordModal").classList.contains("hidden")) {
      closeRecordModal();
      return;
    }
    if (!$("dialogModal").classList.contains("hidden")) closeDialog();
  });
}

async function init() {
  updateThemeButton();
  bindEvents();
  try {
    const data = await api("/api/state");
    applyState(data);
    if (state.month) {
      setFooter(`已打开最近月份 ${formatYm(state.month)}，可在左侧切换其他档案。`);
    } else {
      setFooter("尚未打开月份档案，请点击左侧「新建 / 打开月份」开始。");
    }
  } catch (error) {
    setFooter("无法连接本地服务，请确认 salary-web 正在运行。");
    showToast(error.message || "无法连接本地服务。", "error");
  }
}

init();
