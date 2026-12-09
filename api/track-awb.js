import { requireUser } from "./_auth.js";
const UA =
  "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36";

async function fetchWithTimeout(url, options = {}, timeoutMs = 4500) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  try {
    const resp = await fetch(url, {
      ...options,
      signal: controller.signal,
      headers: { "User-Agent": UA, ...(options.headers || {}) },
    });
    const text = await resp.text();
    return { status: resp.status, text };
  } catch {
    return { status: 0, text: "" };
  } finally {
    clearTimeout(timer);
  }
}

async function checkRivigo(awb) {
  const { status, text } = await fetchWithTimeout(
    "https://zoom-api.rivigo.com/tracking/v2/cnote/bulk/",
    {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        Origin: "https://tracking.mahindralogistics.com",
      },
      body: JSON.stringify({ searchReferenceList: [awb] }),
    }
  );
  if (status === 200 && text) {
    try {
      const data = JSON.parse(text);
      if (data.statusCode === 0 && Array.isArray(data.payload) && data.payload.length) {
        const item = data.payload.find(
          (p) => String(p.cnote || "").trim().toLowerCase() === awb.toLowerCase()
        );
        if (!item) return null;
        const st = item.status || "Found";
        const loc = item.currentLocation || "";
        return { found: true, status: loc ? `${st} (${loc})` : st };
      }
    } catch {}
  }
  return null;
}

async function checkShiprocketCargo(awb) {
  const { status, text } = await fetchWithTimeout(
    `https://api-cargo.shiprocket.in/api/shipment/track_v2/${encodeURIComponent(awb)}/`
  );
  if (status === 200 && text) {
    try {
      const data = JSON.parse(text);
      if (data.success && Array.isArray(data.data) && data.data.length) {
        const item = data.data.find(
          (p) => String(p.waybill_no || "").trim().toLowerCase() === awb.toLowerCase()
        );
        if (!item) return null;
        return {
          found: true,
          status: item.status || item.status_dp || "Found",
          url: `https://app-cargo.shiprocket.in/p/track-shipment-v2?waybillno=${encodeURIComponent(awb)}`,
        };
      }
    } catch {}
  }
  return null;
}

async function checkShiprocket(awb) {
  const { status, text } = await fetchWithTimeout(
    `https://shiprocket.co/tracking/${encodeURIComponent(awb)}`
  );
  if (
    status === 200 &&
    text &&
    !text.toLowerCase().includes("awb not found") &&
    !text.toLowerCase().includes("invalid awb")
  ) {
    const m = text.match(/"current_status"\s*:\s*"([^"]+)"/);
    if (m) return { found: true, status: m[1] };
  }
  return null;
}

async function checkDelhivery(awb) {
  const { status, text } = await fetchWithTimeout(
    `https://dlv-api.delhivery.com/v3/unified-tracking?wbn=${encodeURIComponent(awb)}`
  );
  if (status === 200 && text) {
    try {
      const data = JSON.parse(text);
      const pkg = Array.isArray(data.data) ? data.data[0] || {} : {};
      const st = pkg.status || {};
      const statusText = st.status || pkg.current_status;
      if (statusText) {
        const loc = st.statusLocation || "";
        return { found: true, status: loc ? `${statusText} (${loc})` : statusText };
      }
    } catch {}
  }
  return null;
}

const COURIERS = [
  {
    id: "rivigo",
    name: "Rivigo (Mahindra Logistics)",
    priority: true,
    url: () => "https://tracking.mahindralogistics.com/",
    score: (a) => (/^(\d{9,12}|[A-Za-z0-9]{8,14})$/.test(a) ? 86 : 20),
    check: checkRivigo,
  },
  {
    id: "shiprocket_cargo",
    name: "Shiprocket Cargo",
    priority: true,
    url: (a) => `https://app-cargo.shiprocket.in/p/track-shipment-v2?waybillno=${a}`,
    score: (a) => (/^1000\d{7,10}$/.test(a) ? 96 : 20),
    check: checkShiprocketCargo,
  },
  {
    id: "shiprocket",
    name: "Shiprocket",
    priority: true,
    url: (a) => `https://shiprocket.co/tracking/${a}`,
    score: (a) => (/^[A-Za-z0-9]{8,18}$/.test(a) ? 78 : 20),
    check: checkShiprocket,
  },
  {
    id: "bluedart",
    name: "Blue Dart",
    priority: true,
    url: (a) => `https://www.bluedart.com/tracking?trackFor=0&trackNo=${a}`,
    score: (a) => (/^\d{9,11}$/.test(a) ? 84 : 15),
  },
  {
    id: "ecom",
    name: "Ecom Express",
    priority: true,
    url: (a) => `https://ecomexpress.in/tracking/?awb_field=${a}`,
    score: (a) => (/^\d{9,10}$/.test(a) ? 82 : 15),
  },
  {
    id: "delhivery",
    name: "Delhivery",
    priority: false,
    url: (a) => `https://www.delhivery.com/track-v2/package/${a}`,
    score: (a) => (/^\d{12,15}$/.test(a) ? 92 : 20),
    check: checkDelhivery,
  },
  {
    id: "dtdc",
    name: "DTDC",
    priority: false,
    url: (a) => `https://www.dtdc.in/tracking/tracking_results.asp?Ttype=awb_no&strCnno=${a}`,
    score: (a) => (/^[A-Za-z]\d{8,11}$/.test(a) ? 95 : 20),
  },
  {
    id: "xpressbees",
    name: "Xpressbees",
    priority: false,
    url: (a) => `https://www.xpressbees.com/shipment/tracking?awbNo=${a}`,
    score: (a) => (/^\d{12,15}$/.test(a) ? 82 : 15),
  },
  {
    id: "shadowfax",
    name: "Shadowfax",
    priority: false,
    url: (a) => `https://tracker.shadowfax.in/#/track/${a}`,
    score: (a) => (/^SF\d{8,14}$/i.test(a) ? 88 : 15),
  },
  {
    id: "ekart",
    name: "Ekart Logistics",
    priority: false,
    url: (a) => `https://ekartlogistics.com/track/${a}`,
    score: (a) => (/^(FMP|FMPC|EK)[A-Za-z0-9]{7,15}$/i.test(a) ? 92 : 10),
  },
  {
    id: "indiapost",
    name: "India Post",
    priority: false,
    url: (a) =>
      `https://www.indiapost.gov.in/_layouts/15/dop.portal.tracking/trackconsignment.aspx?${a}`,
    score: (a) => (/^[A-Za-z]{2}\d{9}IN$/i.test(a) ? 98 : 5),
  },
];

export default async function handler(req, res) {
  if (!requireUser(req, res)) return;
  if (req.method !== "POST") {
    return res.status(405).json({ ok: false, error: "Method not allowed" });
  }
  const awb = String(req.body?.awb || "").replace(/\s+/g, "");
  if (!awb || awb.length < 6) {
    return res.status(400).json({ ok: false, error: "Enter a valid AWB number (at least 6 characters)." });
  }

  const liveMap = {};
  await Promise.all(
    COURIERS.filter((c) => c.check).map(async (c) => {
      const r = await c.check(awb);
      if (r && r.found) liveMap[c.id] = r;
    })
  );

  const results = COURIERS.map((c) => {
    const live = liveMap[c.id];
    const baseScore = c.score(awb);
    const isConf = Boolean(live);
    return {
      id: c.id,
      name: c.name,
      url: (live && live.url) || c.url(awb),
      confidence: isConf ? "Confirmed" : baseScore >= 75 ? "Likely Match" : "Other",
      status: isConf ? live.status : "Click to open tracking site",
      priority: c.priority,
      sort_score: isConf ? 1000 + baseScore : baseScore + (c.priority ? 10 : 0),
    };
  }).sort((a, b) => b.sort_score - a.sort_score);

  const confirmed = results.filter((r) => r.confidence === "Confirmed");
  const highConf = results.filter((r) => r.sort_score >= 95);
  const best = confirmed.length ? confirmed : highConf.length ? [highConf[0]] : [];

  return res.status(200).json({
    ok: true,
    awb,
    confirmed,
    best,
    matches: results,
    universal: [
      { name: "17TRACK (Auto-Detect 1,000+ Couriers)", url: `https://t.17track.net/en#nums=${awb}` },
      { name: "AfterShip (Universal Tracker)", url: `https://www.aftership.com/track?num=${awb}` },
    ],
  });
}
