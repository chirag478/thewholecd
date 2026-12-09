// Fetches invoice PDFs from Uniware by sale order, shipping package or invoice code,
// optionally limited to one warehouse (facility). See ./_uniware.js for setup.
import { BASE, getToken, uniwarePost, errorText, listFacilities, trace } from "./_uniware.js";
import { requireUser } from "./_auth.js";

// "PO0000749" -> try "PO0000749/SALE/001", "PO0000749/sale/001", then "PO0000749".
export function saleOrderCandidates(input) {
  const s = String(input || "").trim().replace(/\s+/g, "");
  if (!s) return [];
  const list = /\/sale\//i.test(s)
    ? [s, s.replace(/\/sale\//i, "/SALE/"), s.replace(/\/sale\//i, "/sale/")]
    : [`${s}/SALE/001`, `${s}/sale/001`, s];
  return [...new Set(list)];
}

async function getSaleOrder(input, facility, token) {
  const facilityCodes = facility ? [facility] : undefined;
  let lastError = "";
  for (const code of saleOrderCandidates(input)) {
    const { data } = await uniwarePost("/services/rest/v1/oms/saleorder/get", { code, facilityCodes }, token, facility);
    if (data && data.successful && data.saleOrderDTO) return data.saleOrderDTO;
    lastError = errorText(data, lastError);
  }
  // Fallback: search by display order code / keyword to find the real code.
  const base = String(input).trim().replace(/\/sale\/.*$/i, "");
  for (const body of [{ displayOrderCode: base }, { searchOptions: { searchKey: base, displayLength: 5 } }]) {
    const { data } = await uniwarePost(
      "/services/rest/v1/oms/saleOrder/search",
      { ...body, ...(facilityCodes ? { facilityCodes } : {}) },
      token
    );
    const hit = data && data.successful && (data.elements || [])[0];
    if (hit && hit.code) {
      const got = await uniwarePost("/services/rest/v1/oms/saleorder/get", { code: hit.code, facilityCodes }, token, facility);
      if (got.data && got.data.successful && got.data.saleOrderDTO) return got.data.saleOrderDTO;
    }
  }
  const where = facility ? ` in warehouse ${facility}` : "";
  throw Object.assign(new Error(`Sale order not found${where} (tried ${saleOrderCandidates(input).join(", ")}).${lastError ? ` Uniware said: ${lastError}` : ""}`), { status: 404 });
}

async function invoicePdfByCode(invoiceCode, facility, token) {
  const resp = await fetch(`${BASE}/services/rest/v1/oms/invoice/show?invoiceCodes=${encodeURIComponent(invoiceCode)}`, {
    headers: { Authorization: `bearer ${token}`, ...(facility ? { Facility: facility } : {}) },
  });
  const type = resp.headers.get("content-type") || "";
  if (resp.ok && type.includes("pdf")) return Buffer.from(await resp.arrayBuffer()).toString("base64");
  return null;
}

async function fetchPackagePdf(pkg, facility, token) {
  const label = await uniwarePost("/services/rest/v1/oms/shippingPackage/getInvoiceLabel", { shippingPackageCode: pkg.code }, token, facility);
  if (label.data && label.data.successful && label.data.label) return { pdfBase64: label.data.label };
  if (pkg.invoiceCode) {
    const pdf = await invoicePdfByCode(pkg.invoiceCode, facility, token);
    if (pdf) return { pdfBase64: pdf };
  }
  return { error: errorText(label.data, "Could not download the invoice PDF.") };
}

// Runs fn(facility) for the chosen warehouse, or each warehouse in turn until one succeeds.
async function tryFacilities(facility, token, fn) {
  const list = facility ? [facility] : await listFacilities(token);
  for (const f of list) {
    const r = await fn(f);
    if (r) return r;
  }
  return null;
}

async function invoicesForOrder(order, token, onlyPackage) {
  const items = order.saleOrderItems || [];
  const packages = (order.shippingPackages || []).filter((p) => !onlyPackage || p.code === onlyPackage);
  return Promise.all(
    packages.map(async (pkg) => {
      const item = items.find((i) => i.shippingPackageCode === pkg.code) || {};
      const base = {
        packageCode: pkg.code,
        packageStatus: pkg.status,
        invoiceCode: pkg.invoiceCode || "",
        invoiceDisplayCode: pkg.invoiceDisplayCode || pkg.invoiceCode || "",
        facilityCode: item.facilityCode || "",
        facilityName: item.facilityName || item.facilityCode || "",
      };
      if (!pkg.invoiceCode) return { ...base, error: "Not invoiced yet." };
      return { ...base, ...(await fetchPackagePdf(pkg, item.facilityCode, token)) };
    })
  );
}

function orderSummary(order) {
  return {
    code: order.code,
    status: order.status,
    customerCode: order.customerCode || "",
    customerName: order.billingAddress?.name || "",
  };
}

export default async function handler(req, res) {
  if (!requireUser(req, res)) return;
  if (req.method !== "POST") return res.status(405).json({ ok: false, error: "Method not allowed" });
  const query = String(req.body?.query ?? req.body?.po ?? "").trim();
  const type = req.body?.type || "saleorder";
  const facility = String(req.body?.facility || "").trim();
  if (!query) return res.status(400).json({ ok: false, error: "Enter a number to search." });

  trace.length = 0;
  const fail = (status, error) => res.status(status).json({ ok: false, error, debug: trace.slice(0, 30) });
  try {
    const token = await getToken();

    if (type === "invoice") {
      const hit = await tryFacilities(facility, token, async (f) => {
        const pdf = await invoicePdfByCode(query, f, token);
        return pdf ? { f, pdf } : null;
      });
      if (!hit) return fail(404, `Invoice ${query} not found${facility ? ` in ${facility}` : ""}.`);
      return res.status(200).json({
        ok: true, code: query, status: "", customerName: "",
        invoices: [{ packageCode: "", packageStatus: "", invoiceCode: query, invoiceDisplayCode: query, facilityCode: hit.f, facilityName: hit.f, pdfBase64: hit.pdf }],
      });
    }

    if (type === "package") {
      const hit = await tryFacilities(facility, token, async (f) => {
        const { data } = await uniwarePost("/services/rest/v1/oms/shippingPackage/getShippingPackageDetails", { shippingPackageCode: query }, token, f);
        const dto = data && data.successful && data.shippingPackageDetailDTO;
        return dto && dto.saleOrderCode ? { f, saleOrderCode: dto.saleOrderCode } : null;
      });
      if (!hit) return fail(404, `Shipping package ${query} not found${facility ? ` in ${facility}` : ""}.`);
      const order = await getSaleOrder(hit.saleOrderCode, hit.f, token);
      return res.status(200).json({ ok: true, ...orderSummary(order), invoices: await invoicesForOrder(order, token, query) });
    }

    const order = await getSaleOrder(query, facility, token);
    return res.status(200).json({ ok: true, ...orderSummary(order), invoices: await invoicesForOrder(order, token) });
  } catch (err) {
    return fail(err.status || 502, err?.message || "Uniware request failed.");
  }
}
