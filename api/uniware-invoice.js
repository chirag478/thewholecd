// Fetches invoice PDFs for one Uniware sale order.
// Needs Vercel environment variables UNIWARE_USERNAME and UNIWARE_PASSWORD
// (and optionally UNIWARE_TENANT, default "twt" -> https://twt.unicommerce.com).
// API docs: https://documentation.unicommerce.com/docs/oauth.html,
// saleorder-get.html, shippingpackage-getinvoicelabel.html, getinvoicepdf-by-invoicecode.html

const TENANT = process.env.UNIWARE_TENANT || "twt";
const BASE = `https://${TENANT}.unicommerce.com`;

let cachedToken = null; // { token, expiresAt }

async function getToken() {
  if (cachedToken && cachedToken.expiresAt > Date.now() + 60_000) return cachedToken.token;
  const username = process.env.UNIWARE_USERNAME;
  const password = process.env.UNIWARE_PASSWORD;
  if (!username || !password) {
    const missing = [!username && "UNIWARE_USERNAME", !password && "UNIWARE_PASSWORD"].filter(Boolean).join(" and ");
    const env = process.env.VERCEL_ENV ? ` (${process.env.VERCEL_ENV} deployment)` : "";
    throw new Error(`Uniware login is not set up: ${missing} missing${env}. Add it in Vercel → Settings → Environment Variables for this environment, then redeploy.`);
  }
  const qs = new URLSearchParams({
    grant_type: "password",
    client_id: "my-trusted-client",
    username,
    password,
  });
  const resp = await fetch(`${BASE}/oauth/token?${qs}`, { headers: { "Content-Type": "application/json" } });
  const data = await resp.json().catch(() => ({}));
  if (!resp.ok || !data.access_token) {
    throw new Error("Uniware login failed. Check UNIWARE_USERNAME / UNIWARE_PASSWORD (the user must be an Uniware Admin).");
  }
  cachedToken = { token: data.access_token, expiresAt: Date.now() + (Number(data.expires_in) || 3600) * 1000 };
  return cachedToken.token;
}

async function uniwarePost(path, body, token, facility) {
  const headers = { "Content-Type": "application/json", Authorization: `bearer ${token}` };
  if (facility) headers.Facility = facility;
  const resp = await fetch(`${BASE}${path}`, { method: "POST", headers, body: JSON.stringify(body) });
  const data = await resp.json().catch(() => ({}));
  return { status: resp.status, data };
}

function errorText(data, fallback) {
  const e = (data && data.errors && data.errors[0]) || {};
  return e.description || e.message || (data && data.message) || fallback;
}

// "PO0000749" -> "PO0000749/sale/001"; full codes are kept as typed.
export function toSaleOrderCode(input) {
  const s = String(input || "").trim().replace(/\s+/g, "");
  if (!s) return "";
  return /\/sale\//i.test(s) ? s : `${s}/sale/001`;
}

async function fetchInvoicePdf(pkg, facility, token) {
  const label = await uniwarePost(
    "/services/rest/v1/oms/shippingPackage/getInvoiceLabel",
    { shippingPackageCode: pkg.code },
    token,
    facility
  );
  if (label.data && label.data.successful && label.data.label) {
    return { pdfBase64: label.data.label };
  }
  // Fallback: PDF by invoice code.
  if (pkg.invoiceCode) {
    const resp = await fetch(
      `${BASE}/services/rest/v1/oms/invoice/show?invoiceCodes=${encodeURIComponent(pkg.invoiceCode)}`,
      { headers: { Authorization: `bearer ${token}`, ...(facility ? { Facility: facility } : {}) } }
    );
    const type = resp.headers.get("content-type") || "";
    if (resp.ok && type.includes("pdf")) {
      return { pdfBase64: Buffer.from(await resp.arrayBuffer()).toString("base64") };
    }
  }
  return { error: errorText(label.data, "Could not download the invoice PDF.") };
}

export default async function handler(req, res) {
  if (req.method !== "POST") {
    return res.status(405).json({ ok: false, error: "Method not allowed" });
  }
  const code = toSaleOrderCode(req.body?.po);
  if (!code) return res.status(400).json({ ok: false, error: "Enter a PO / sale order number." });

  try {
    const token = await getToken();
    const so = await uniwarePost("/services/rest/v1/oms/saleorder/get", { code }, token);
    if (!so.data || !so.data.successful || !so.data.saleOrderDTO) {
      return res.status(404).json({ ok: false, code, error: errorText(so.data, `Sale order ${code} not found in Uniware.`) });
    }
    const order = so.data.saleOrderDTO;
    const items = order.saleOrderItems || [];
    const packages = order.shippingPackages || [];

    const invoices = await Promise.all(
      packages.map(async (pkg) => {
        const item = items.find((i) => i.shippingPackageCode === pkg.code) || {};
        const base = {
          packageCode: pkg.code,
          packageStatus: pkg.status,
          invoiceCode: pkg.invoiceCode || "",
          invoiceDisplayCode: pkg.invoiceDisplayCode || pkg.invoiceCode || "",
          facilityCode: item.facilityCode || "",
          facilityName: item.facilityName || item.facilityCode || "",
          noOfItems: pkg.noOfItems,
        };
        if (!pkg.invoiceCode) return { ...base, error: "Not invoiced yet." };
        return { ...base, ...(await fetchInvoicePdf(pkg, item.facilityCode, token)) };
      })
    );

    return res.status(200).json({
      ok: true,
      code,
      status: order.status,
      customerCode: order.customerCode || "",
      customerName: order.billingAddress?.name || "",
      invoices,
    });
  } catch (err) {
    return res.status(502).json({ ok: false, code, error: err?.message || "Uniware request failed." });
  }
}
