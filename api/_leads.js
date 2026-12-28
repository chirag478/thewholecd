// Sorting the partnerships inbox (Leads tab). Free: plain rules, no AI service.
// classify() turns one email thread into a card: which bucket it belongs to (lead / event / creator /
// vendor / other), a 0-100 priority score, and facts pulled out of the text (company, kind, city,
// size, deadline, a short summary). Kept free of I/O so it is easy to test and tune.

const FREE_MAIL = /@(gmail|googlemail|yahoo|ymail|hotmail|outlook|live|icloud|me|rediffmail|rediff|proton|protonmail|aol|zoho|gmx)\.[a-z.]+$/i;
const EDU_MAIL = /(\.edu|\.ac\.[a-z]{2}|\.edu\.[a-z]{2})$|@(.*\.)?(iit|iim|nit|bits|vit|srm|manipal|amity|nmims|flame|somaiya|tips|christ|symbiosis|aiesec)[a-z0-9-]*\./i;
const OUR_DOMAIN = /@thewholetruthfoods\.com$/i;

// Words that mean "someone wants to buy, stock or sell our products".
const LEAD_WORDS = [
  [/\bstock(ing)?\b|\bshelves?\b|\blist(ing)? (your|the whole truth)/i, 14],
  [/\bdistribut(e|or|ors|ion|orship)\b|\bdealer(ship)?\b|\bsuper ?stockist|\bstockist/i, 16],
  [/\bwholesale\b|\bbulk\b|\bb2b\b|\bprocure(ment)?\b|\btrade enquiry|\btrade inquiry|\btrade partnership/i, 16],
  [/\bimport(ing|er)?\b|\bexport(ing|er)? (your|the whole truth)/i, 10],
  [/\bretail(er|ers)?\b|\bsupermarket|\bhypermarket|\bkirana|\bconvenience store|\bpharmacy|\bchemist/i, 10],
  [/\bf ?& ?b\b|\bmenu\b|\bcaf[eé]s?\b|\brestaurant|\bqsr\b|\bhoreca\b|\bcatering\b|\bcanteen\b|\bcafeteria/i, 12],
  [/\bhotels?\b|\bresorts?\b|\bcinemas?\b|\bmultiplex|\bairlines?\b|\bairports?\b|\blounge/i, 10],
  [/\bgyms?\b|\bfitness (studio|centre|center|club|chain)|\bclinics?\b|\bhospital/i, 6],
  [/\bcorporate gifting|\bgift hampers?\b|\bemployee (gifting|wellness box)|\boffice pantry|\bpantry\b/i, 10],
  [/\bvending\b|\bfranchise\b|\bsampling\b|\bpilot\b/i, 6],
  [/\b(price list|pricing|quotation|quote|rates|margins?|moq)\b/i, 8],
  [/\brequirement for\b|\bwe (would like|want|wish) to (order|buy|purchase|stock|introduce)|\bpurchase order\b/i, 14]
];
// Influencers, creators and content pitches.
const CREATOR_WORDS = /\binstagram\b|\breels?\b|\bugc\b|\bcreators?\b|\binfluencer|\bfollowers\b|\bviews\b|\byoutube\b|\bvlogs?\b|\bbarter\b|\bpaid collab|\bcontent\b|\bpodcast|\bcomedy\b|\bmedia kit|\bpage\b/i;
// College fests, events and sponsorship asks.
const EVENT_WORDS = /\bfest\b|\bfestival\b|\bhackathon|\bsponsor(ship|ing)?\b|\bconclave|\bsummit\b|\bmun\b|model united nations|\bcollege\b|\buniversity\b|\bstudent (society|club|body)|\be-?cell\b|\bclub\b|\bcampus event|\bmarathon\b|\biit\b|\biim\b|\bnit\b|\bstudents\b|\b(fun )?run\b|\btournament|\bchampionship|\bwinner gifting/i;
// People selling us something (services, suppliers, agencies, jobs).
const VENDOR_WORDS = /\bagency\b|\bour services\b|\bwe (offer|provide|help brands|support (fmcg )?brands)|\bpackaging\b|\bwarehous(e|ing)|\b3pl\b|\blogistics\b|\bseo\b|\bwebsite\b|\bperformance marketing|\bgrowth (kit|partner|partnership)|\bteardown\b|\brecruit(ment|ing)\b|\bhr services|\btalent\b|\breal estate|\bsupplier\b|\braw material|\bingredients? supply|\bcocoa powder|\bgum acacia|\badvisory\b|\bconsult(ant|ing)\b|\bproduction (house|support)|\bvideo production|\bapp development|\bsoftware\b|\bemail (marketing|retention)|\bretention strategy|\bdata feed|\bad media|\bbillboards?|\booh\b|\badvertising\b|\bcoupon|\baffiliate program|\bsales (&|and) marketing roles|\bapplication for\b|\bresume\b|\bcv\b|\bwedding invitation|\bbirthday surprise|\bfree (sample|samples|product)s?\b|\bstudent request|\btry your/i;

// Strong "we sell a service" phrases count three times.
const VENDOR_STRONG = /\b3pl\b|\bfulfil?ment services|\bwarehousing\b|\bpackaging\b|\breaching \d+ (b2b )?buyers|\bmore shelves and online listings|\bwe (help|support) (fmcg |d2c )?brands|\bour (agency|team) (helps|has helped)|\bmarketplace (growth|management|fulfil?ment)/i;

const KINDS = [
  ["Hotel", /\bhotels?\b|\bresorts?\b|\bvivanta\b|\btaj\b|\bmarriott|\bhyatt|\bitc\b|\boberoi|\blemon tree/i],
  ["Cinema & play", /\bcinemas?\b|\bcin[eé]polis|\bpvr\b|\binox\b|\bmultiplex|\bbowling|\bgaming\b|\bplay ?zone|\bentertainment/i],
  ["Café / restaurant", /\bcaf[eé]s?\b|\brestaurant|\bqsr\b|\bdiner\b|\bbrunch|\bf ?& ?b\b|\bcatering|\bcanteen|\bkitchen/i],
  ["Gym / fitness", /\bgyms?\b|\bfitness\b|\bstudio\b|\bcrossfit|\byoga\b/i],
  ["Pharmacy / clinic", /\bpharmacy|\bchemist|\bclinic|\bhospital|\bhealth group|\bpolyclinic|\bwellness centre/i],
  ["Distributor", /\bdistribut|\bdealer|\bstockist|\bwholesale/i],
  ["Export / import", /\bimport|\bexport|\bnepal|\bbahrain|\buae\b|\bdubai|\baustralia|\bsingapore|\bqatar|\bsaudi|\boman\b|\bkuwait|\bsri lanka|\bbangladesh/i],
  ["Corporate / bulk", /\bcorporate|\bbulk\b|\bgifting|\bpantry|\bemployees?\b|\bprocure/i],
  ["Retail", /\bretail|\bstore|\bsupermarket|\bmart\b|\bshop\b/i]
];

const CITIES = ["Mumbai", "Navi Mumbai", "Thane", "Pune", "Delhi", "New Delhi", "Gurugram", "Gurgaon", "Noida", "Ghaziabad", "Faridabad",
  "Bengaluru", "Bangalore", "Hyderabad", "Chennai", "Kolkata", "Ahmedabad", "Surat", "Vadodara", "Jaipur", "Lucknow", "Kanpur", "Chandigarh",
  "Mohali", "Ludhiana", "Amritsar", "Indore", "Bhopal", "Nagpur", "Nashik", "Goa", "Kochi", "Cochin", "Thrissur", "Kozhikode", "Trivandrum",
  "Thiruvananthapuram", "Coimbatore", "Madurai", "Mysuru", "Mysore", "Mangaluru", "Visakhapatnam", "Vijayawada", "Bhubaneswar", "Guwahati",
  "Siliguri", "Patna", "Ranchi", "Raipur", "Dehradun", "Varanasi", "Udaipur", "Jodhpur", "Rajkot", "Pathanamthitta", "Raichur",
  "Dubai", "Abu Dhabi", "UAE", "Nepal", "Kathmandu", "Bahrain", "Australia", "Singapore", "Qatar", "Doha", "Oman", "Saudi Arabia", "Sri Lanka", "London"];
const CITY_RE = new RegExp(`\\b(${CITIES.map((c) => c.replace(/ /g, "\\s+")).join("|")})\\b`, "i");
const CITY_ALIAS = { Bangalore: "Bengaluru", Gurgaon: "Gurugram", Cochin: "Kochi", Mysore: "Mysuru", Trivandrum: "Thiruvananthapuram", "New Delhi": "Delhi" };

const MONTHS = "jan(uary)?|feb(ruary)?|mar(ch)?|apr(il)?|may|june?|july?|aug(ust)?|sep(t|tember)?|oct(ober)?|nov(ember)?|dec(ember)?";

// Pull "12,000 protein bars", "50 locations", "4 outlets" style size hints.
function sizeHint(t) {
  const qty = t.match(/\b(\d{1,3}(?:,\d{2,3})+|\d{3,7})\s*(?:\+\s*)?(protein bars|bars|units|pcs|pieces|boxes|packs|cartons|cases|kgs?|jars|tubs)\b/i);
  const sites = t.match(/\b(\d{1,4})\+?\s*(outlets|stores|locations|branches|caf[eé]s|gyms|centres|centers|clinics|properties|hotels|screens|cinemas|venues|pharmacies|offices|employees|members)\b/i);
  const out = [];
  if (qty) out.push(`${qty[1]} ${qty[2].toLowerCase()}`);
  if (sites) out.push(`${sites[1]} ${sites[2].toLowerCase()}`);
  return out.join(" · ");
}

function deadline(t) {
  const m = t.match(new RegExp(`\\b(?:by|before|on or before|latest by|deliver(?:ed|y)? by)\\s+(\\d{1,2}(?:st|nd|rd|th)?\\s+(?:${MONTHS})\\b(?:,?\\s*\\d{4})?|(?:${MONTHS})\\s+\\d{1,2}(?:st|nd|rd|th)?(?:,?\\s*\\d{4})?)`, "i"));
  return m ? m[1].replace(/\s+/g, " ") : "";
}

const GENERIC_PART = /whole ?truth|^twt$|partnership|collaboration|collab|proposal|enquiry|inquiry|opportunity|request|introduction|follow[- ]?up|^re$|^fwd?$|b2b|business|^\s*$/i;
// A short company name: from "X × The Whole Truth" subjects, a "from X" / "at X" / "for X" phrase,
// or the sender's own domain (locobear.com -> Locobear).
function companyName(subject, text, from, name) {
  const s = String(subject || "").replace(/^(re|fwd?|fw)\s*:\s*/i, "");
  const pair = s.match(/(?:the whole truth(?: foods)?|twt)\s*(?:[x×]|and|&)\s*([^|–—:\-(,]{2,40})/i) || s.match(/([^|–—:\-(,]{2,40}?)\s*(?:[x×]|and|&)\s*(?:the whole truth|twt)/i);
  if (pair && !GENERIC_PART.test(pair[1].trim())) return tidyCompany(pair[1]);
  const phrase = String(text || "").match(/\b(?:greetings from|i run brand partnerships for|i lead [^.]{0,60}? at|on behalf of|founder of|founder,|ceo of|cmo of|manager at|i am .{0,30}? from|we are|i'm .{0,30}? from)\s+([A-Z][\w&'’.é-]*(?:\s+(?:[A-Z][\w&'’.é-]*|of|by|&))*)/);
  if (phrase && !GENERIC_PART.test(phrase[1])) return tidyCompany(phrase[1]);
  const part = s.replace(/\s*\([^)]*\)/g, "").split(/\s+[|–—:-]\s+|\s*\|\s*/).map((x) => x.trim()).find((x) => !GENERIC_PART.test(x) && /^([A-Z][\w&'’.é]*|by|of|&)(\s+([A-Z][\w&'’.é]*|by|of|&)){0,4}$/.test(x) && /^[A-Z]/.test(x) && x.length < 40);
  if (part) return tidyCompany(part);
  const domain = String(from || "").split("@")[1] || "";
  if (domain && !FREE_MAIL.test("@" + domain) && !EDU_MAIL.test("@" + domain)) {
    const base = domain.split(".")[0];
    return base.charAt(0).toUpperCase() + base.slice(1);
  }
  return tidyCompany(name || "") || "";
}
function tidyCompany(v) {
  let t = String(v).split(/\.\s|[()]/)[0];
  const w = t.trim().split(/\s+/), half = w.length / 2;
  if (w.length % 2 === 0 && w.slice(0, half).join(" ").toLowerCase() === w.slice(half).join(" ").toLowerCase()) t = w.slice(0, half).join(" ");
  return t.replace(/\s+(team|pvt\.?|private|ltd\.?|limited|llp|llc|inc\.?)\b.*$/i, "").replace(/[!.,;:]+$/, "").trim().slice(0, 40);
}

function cityOf(t) {
  const m = t.match(CITY_RE);
  if (!m) return "";
  const c = CITIES.find((x) => x.toLowerCase() === m[1].replace(/\s+/g, " ").toLowerCase()) || m[1];
  return CITY_ALIAS[c] || c;
}

// One or two sentences that say what they want, without greetings, phone numbers or email addresses.
const GREETING = /^(hi|hello|hey|dear|greetings|good (morning|afternoon|evening)|hope|i hope|trust|warm|namaste|respected)\b/i;
export function summarize(text, max = 230) {
  const clean = String(text || "")
    .replace(/\S+@\S+\.\S+/g, "")
    .replace(/(\+?\d[\d\s-]{8,}\d)/g, "")
    .replace(/https?:\/\/\S+/g, "")
    .replace(/\s+/g, " ")
    .trim();
  const sentences = clean.split(/(?<=[.!?])\s+/).map((x) => x.trim().replace(/^(hi|hello|hey|dear)\b[^,.!?]{0,30}[,!]\s*/i, "")).filter((x) => x.length > 12);
  const useful = sentences.filter((x) => !GREETING.test(x) && !/^(my name is|i am writing|i'm writing|this is)\b/i.test(x));
  const ranked = useful.filter((x) => LEAD_WORDS.some(([re]) => re.test(x)));
  const pick = (ranked.length ? ranked : useful.length ? useful : sentences).slice(0, 2).join(" ");
  return pick.length > max ? pick.slice(0, max - 1).replace(/\s+\S*$/, "") + "…" : pick;
}

// thread: { from, name, subject, text, count, fromUs (number of our replies), lastFromUs (bool) }
export function classify(thread) {
  const from = String(thread.from || "").toLowerCase();
  const subject = String(thread.subject || "");
  const text = String(thread.text || "");
  const all = `${subject}\n${thread.name || ""}\n${text}`;
  const free = FREE_MAIL.test(from);
  const edu = EDU_MAIL.test(from);

  let lead = 0;
  for (const [re, w] of LEAD_WORDS) if (re.test(all)) lead += w;
  const creator = (all.match(new RegExp(CREATOR_WORDS.source, "gi")) || []).length + (/@[a-z0-9._]{3,}\b/i.test(subject + " " + text.slice(0, 400)) && !/@[a-z0-9-]+\.[a-z]{2,}/i.test(subject) ? 2 : 0);
  const event = (all.match(new RegExp(EVENT_WORDS.source, "gi")) || []).length + (edu ? 3 : 0);
  const vendor = (all.match(new RegExp(VENDOR_WORDS.source, "gi")) || []).length + (all.match(new RegExp(VENDOR_STRONG.source, "gi")) || []).length * 3;

  const size = sizeHint(all);
  const due = deadline(all);

  let bucket;
  if (OUR_DOMAIN.test(from) && !thread.count) bucket = "other";
  else if (VENDOR_STRONG.test(all) && !/bars|units|pcs|pieces|boxes|packs|cartons|cases|kg|jars|tubs/.test(size)) bucket = vendor ? "vendor" : "other";
  else if (lead >= 16 && lead >= creator * 6 && lead >= event * 6 && lead >= vendor * 5) bucket = "lead";
  else if (event >= 2 && event >= creator) bucket = "event";
  else if (creator >= 2) bucket = "creator";
  else if (vendor >= 1) bucket = "vendor";
  else if (lead >= 10) bucket = "lead";
  else bucket = "other";
  // A real quantity or a deadline from a company address is a lead whatever else the mail says.
  if (bucket !== "lead" && !free && !edu && (size && /bars|units|pcs|pieces|boxes|packs|cartons|cases|kg|jars|tubs/.test(size) || due) && lead >= 10) bucket = "lead";

  // Priority: how strong the buying signal is, plus company address, size, deadline and follow-ups.
  let score = Math.min(45, lead);
  if (!free && !edu) score += 18;
  if (size) score += /bars|units|pcs|pieces|boxes|packs|cartons|cases|kg|jars|tubs/.test(size) ? 18 : 10;
  if (due) score += 12;
  if (/\b(head|lead|director|vp|vice president|founder|co-founder|ceo|coo|cmo|gm|general manager|procurement|purchase manager|category manager|alliances)\b/i.test(text.slice(0, 600))) score += 6;
  const theirMails = Math.max(1, Number(thread.count || 1) - Number(thread.fromUs || 0));
  if (theirMails > 1 && !thread.lastFromUs) score += 8;
  if (/^(re|fwd?)\s*:|follow(ing)?[- ]?up/i.test(subject) && !thread.fromUs) score += 4;
  if (text.length < 90) score -= 12; // one-line mails ("want product") rarely go anywhere
  score -= Math.min(20, creator * 4 + event * 4 + vendor * 3);
  score = Math.max(0, Math.min(100, Math.round(score)));

  const kind = bucket === "lead" ? (KINDS.find(([, re]) => re.test(all)) || ["Other"])[0] : "";
  return {
    bucket,
    score: bucket === "lead" ? score : Math.min(score, 30),
    kind,
    company: companyName(subject, text, from, thread.name),
    city: cityOf(all),
    size,
    deadline: due,
    summary: summarize(text)
  };
}

export const BUCKETS = ["lead", "event", "creator", "vendor", "other"];
