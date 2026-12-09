/**
 * Lets THE WHOLE CD app add and edit rows in the CD clients sheet.
 *
 * Setup (once):
 * 1. In the CD clients Google Sheet: Extensions → Apps Script. Replace the code with this file. Save.
 * 2. Project Settings (gear) → Script Properties → Add property:
 *      SECRET = a long random password (same value as CD_SHEET_SECRET in Vercel).
 * 3. Deploy → New deployment → type "Web app".
 *      Execute as: Me.  Who has access: Anyone.  Deploy, then authorize.
 * 4. Copy the Web app URL into Vercel as CD_SHEET_WEBHOOK_URL.
 *
 * Updating: paste this whole file over the old code, Save, then Deploy → Manage deployments →
 * Edit (pencil) → Version: New version → Deploy. The Web app URL stays the same.
 *
 * CD clients:  { secret, tab, action: "append" | "update", matchName?, cells: [[colIndex, value], ...] }
 *              colIndex is 0-based (0 = column A).
 * PI orders (tab "PI Orders", created automatically):
 *   { secret, action: "ordersList", columns }
 *   { secret, action: "ordersUpsert", email, columns, orders: [{ id, rows: [[...], ...] }] }
 *   { secret, action: "ordersDelete", email, columns, id }
 */
var ORDERS_TAB = "PI Orders";
function doPost(e) {
  try {
    var req = JSON.parse(e.postData.contents);
    var secret = PropertiesService.getScriptProperties().getProperty("SECRET");
    if (!secret || req.secret !== secret) return reply({ ok: false, error: "Not authorized." });
    if (String(req.action || "").indexOf("orders") === 0) return reply(handleOrders(req));

    var sheet = SpreadsheetApp.getActiveSpreadsheet().getSheetByName(req.tab);
    if (!sheet) return reply({ ok: false, error: "Tab not found: " + req.tab });

    var lock = LockService.getScriptLock();
    lock.waitLock(20000);
    try {
      var values = sheet.getDataRange().getValues();
      var headerRow = -1;
      for (var r = 0; r < values.length; r++) {
        if (values[r].some(function (c) { return String(c).trim().toLowerCase() === "customer name"; })) { headerRow = r; break; }
      }
      if (headerRow < 0) return reply({ ok: false, error: "Header row with 'Customer Name' not found." });
      var nameCol = values[headerRow].map(function (c) { return String(c).trim().toLowerCase(); }).indexOf("customer name");

      var targetRow; // 1-based sheet row
      if (req.action === "update") {
        var want = String(req.matchName || "").trim().toLowerCase();
        for (var i = headerRow + 1; i < values.length; i++) {
          if (String(values[i][nameCol]).trim().toLowerCase() === want) { targetRow = i + 1; break; }
        }
        if (!targetRow) return reply({ ok: false, error: "Client not found in sheet: " + req.matchName });
      } else {
        var last = headerRow; // last row with a customer name
        for (var j = headerRow + 1; j < values.length; j++) {
          if (String(values[j][nameCol]).trim() !== "") last = j;
        }
        targetRow = last + 2;
        var prevNo = Number(values[last][0]);
        if (nameCol > 0 && last > headerRow && !isNaN(prevNo) && prevNo > 0) sheet.getRange(targetRow, 1).setValue(prevNo + 1);
        else if (nameCol > 0 && last === headerRow) sheet.getRange(targetRow, 1).setValue(1);
      }

      (req.cells || []).forEach(function (cell) {
        sheet.getRange(targetRow, Number(cell[0]) + 1).setValue(cell[1]);
      });
      return reply({ ok: true, row: targetRow });
    } finally {
      lock.releaseLock();
    }
  } catch (err) {
    return reply({ ok: false, error: String(err) });
  }
}

// ---------- PI order history ----------
function ordersSheet(columns) {
  var ss = SpreadsheetApp.getActiveSpreadsheet();
  var sh = ss.getSheetByName(ORDERS_TAB);
  if (!sh) {
    sh = ss.insertSheet(ORDERS_TAB);
    sh.getRange(1, 1, 1, columns.length).setValues([columns]).setFontWeight("bold").setBackground("#f3e6ea");
    sh.setFrozenRows(1);
    sh.getRange(1, 1, sh.getMaxRows(), columns.length).setNumberFormat("@"); // keep everything as typed
  }
  return sh;
}

function handleOrders(req) {
  var columns = req.columns || [];
  var lock = LockService.getScriptLock();
  lock.waitLock(25000);
  try {
    var sh = ordersSheet(columns);
    var values = sh.getDataRange().getValues();
    var head = values[0].map(function (h) { return String(h).trim(); });
    var idCol = head.indexOf("Order ID"), byCol = head.indexOf("Placed By");
    if (req.action === "ordersList") {
      return { ok: true, values: values.map(function (r) { return r.map(function (c) { return c instanceof Date ? c.toISOString() : c; }); }) };
    }
    var email = String(req.email || "").toLowerCase();
    // rows (1-based) of each order id, and who placed it
    var rowsOf = {}, ownerOf = {};
    for (var i = 1; i < values.length; i++) {
      var id = String(values[i][idCol]).trim();
      if (!id) continue;
      (rowsOf[id] = rowsOf[id] || []).push(i + 1);
      if (!ownerOf[id]) ownerOf[id] = String(values[i][byCol]).trim().toLowerCase();
    }
    if (req.action === "ordersDelete") {
      var del = rowsOf[String(req.id)] || [];
      if (del.length && ownerOf[String(req.id)] !== email) return { ok: true, deleted: 0, notYours: true };
      del.sort(function (a, b) { return b - a; }).forEach(function (r) { sh.deleteRow(r); });
      return { ok: true, deleted: del.length };
    }
    if (req.action === "ordersUpsert") {
      var saved = [], skipped = [], toDelete = [], toAppend = [];
      (req.orders || []).forEach(function (o) {
        var id = String(o.id);
        if (rowsOf[id] && ownerOf[id] && ownerOf[id] !== email) { skipped.push(id); return; } // someone else's order
        (rowsOf[id] || []).forEach(function (r) { toDelete.push(r); });
        (o.rows || []).forEach(function (row) { toAppend.push(row); });
        saved.push(id);
      });
      toDelete.sort(function (a, b) { return b - a; }).forEach(function (r) { sh.deleteRow(r); });
      if (toAppend.length) {
        var start = sh.getLastRow() + 1;
        var rng = sh.getRange(start, 1, toAppend.length, toAppend[0].length);
        rng.setNumberFormat("@");
        rng.setValues(toAppend);
      }
      return { ok: true, saved: saved, skipped: skipped };
    }
    return { ok: false, error: "Unknown action: " + req.action };
  } finally {
    lock.releaseLock();
  }
}

function reply(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON);
}
