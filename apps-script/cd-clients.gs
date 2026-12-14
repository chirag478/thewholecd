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
 * Request body (JSON): { secret, tab, action: "append" | "update" | "delete", matchName?, cells: [[colIndex, value], ...] }
 * colIndex is 0-based (0 = column A).
 * "delete" removes the row whose Customer Name is matchName and renumbers the # column below it.
 * It is used by "Move to Active": the client is first added to Active, then removed from Potential.
 *
 * Updating from an older copy of this script: paste this file over the old code, Save, then
 * Deploy → Manage deployments → (pencil) Edit → Version: New version → Deploy. The Web app URL stays the same.
 */
var SCRIPT_VERSION = 2; // the app only asks for "delete" when a reply says version 2 or later
function doPost(e) {
  try {
    var req = JSON.parse(e.postData.contents);
    var secret = PropertiesService.getScriptProperties().getProperty("SECRET");
    if (!secret || req.secret !== secret) return reply({ ok: false, error: "Not authorized." });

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

      if (req.action === "delete") {
        var del = String(req.matchName || "").trim().toLowerCase();
        for (var d = headerRow + 1; d < values.length; d++) {
          if (String(values[d][nameCol]).trim().toLowerCase() === del) {
            var no = Number(values[d][0]);
            sheet.deleteRow(d + 1);
            // Keep the # column (A) in sequence: rows below move up one number.
            if (nameCol > 0 && !isNaN(no) && no > 0) {
              for (var k = d + 1; k < values.length; k++) {
                var n = Number(values[k][0]);
                if (String(values[k][0]).trim() !== "" && !isNaN(n) && n > 0) sheet.getRange(k, 1).setValue(n - 1);
              }
            }
            return reply({ ok: true, deleted: true, row: d + 1, version: SCRIPT_VERSION });
          }
        }
        return reply({ ok: false, error: "Client not found in sheet: " + req.matchName, version: SCRIPT_VERSION });
      }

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
      return reply({ ok: true, row: targetRow, version: SCRIPT_VERSION });
    } finally {
      lock.releaseLock();
    }
  } catch (err) {
    return reply({ ok: false, error: String(err) });
  }
}

function reply(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON);
}
