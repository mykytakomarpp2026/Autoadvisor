// Тести ядра: формули, округлення, перевірка введення, довідник, збереження стану.
#include "../src/core/calc.hpp"
#include "../src/core/catalog_embedded.hpp"
#include "../src/core/store.hpp"
#include "check.hpp"

using namespace aa;

static Catalog load(const std::string& text) {
    Catalog c;
    std::string err;
    bool ok = loadCatalog(text, c, err);
    CHECK_MSG(ok, err);
    return c;
}

static std::string replaceOnce(std::string s, const std::string& a, const std::string& b) {
    size_t p = s.find(a);
    if (p != std::string::npos) s.replace(p, a.size(), b);
    else CHECK_MSG(false, "не знайдено в JSON: " + a);
    return s;
}

static std::string loadErr(const std::string& text) {
    Catalog c;
    std::string err;
    CHECK(!loadCatalog(text, c, err));
    return err;
}

void runCoreTests() {
    const std::string base = CATALOG_EMBEDDED;
    Catalog cat = load(base);

    // ---- числа й гроші ----
    long long v = 0;
    CHECK(parseScaled("1.40", 2, v) && v == 140);
    CHECK(parseScaled("1,4", 2, v) && v == 140);
    CHECK(parseScaled("0.005", 2, v) && v == 1);   // рівно пів цента — вгору
    CHECK(parseScaled("0.0049", 2, v) && v == 0);  // менше півцента — вниз
    CHECK(!parseScaled("-1", 2, v));
    CHECK(!parseScaled("1e3", 2, v));
    CHECK(!parseScaled("", 2, v));
    CHECK(!parseScaled("1,2,3", 2, v));
    CHECK_EQ(money(285005), std::string("$2\xC2\xA0" "850,05"));
    CHECK_EQ(money(780000), std::string("$7\xC2\xA0" "800"));
    CHECK_EQ(money(0), std::string("$0"));
    CHECK_EQ(l100Str(520), std::string("5,2"));
    CHECK_EQ(l100Str(1000), std::string("10"));

    // ---- демо з ТЗ: пробіг 15 000, пальне $1,40 ----
    CalcOutcome o = calculate(cat, "15000", 4, 5, 140);
    CHECK(o.error.empty());
    CHECK_EQ(o.rows[0].car->name, std::string("Авто Б"));
    CHECK_EQ(o.rows[0].k.fuel, 126000LL);
    CHECK_EQ(o.rows[0].k.total(), 251000LL);
    CHECK_EQ(o.rows[1].k.fuel, 210000LL);
    CHECK_EQ(o.rows[1].k.total(), 355000LL);
    CHECK_EQ(o.rows[0].k.depreciation, 80000LL);
    CHECK_EQ(o.rows[1].k.depreciation, 70000LL);
    CHECK(o.noteBody.find("дорожче при купівлі на $1\xC2\xA0" "000") != std::string::npos);
    CHECK(o.noteBody.find("на $1\xC2\xA0" "040") != std::string::npos);

    // ---- пробіг 0 ----
    o = calculate(cat, "0", 4, 5, 140);
    CHECK(o.error.empty());
    CHECK_EQ(o.rows[0].k.fuel, 0LL);
    CHECK_EQ(o.rows[1].k.fuel, 0LL);
    CHECK_EQ(o.rows[0].k.total(), 125000LL);  // Б: 150 + 300 + 800
    CHECK_EQ(o.rows[1].k.total(), 145000LL);  // А: 150 + 600 + 700

    // ---- некоректний пробіг ----
    for (const char* bad : {"-5", "abc", "1.5", "", "   ", "1e3", "99999999", "1000001", "15,5"}) {
        o = calculate(cat, bad, 4, 5, 140);
        CHECK_MSG(!o.error.empty() && o.rows.empty(), bad);
    }
    o = calculate(cat, "15 000", 4, 5, 140);  // пробіли між цифрами дозволені
    CHECK(o.error.empty() && o.km == 15000);
    CHECK(!calculate(cat, "100", 4, 4, 140).error.empty());   // те саме авто двічі
    CHECK(!calculate(cat, "100", 4, 99, 140).error.empty());  // нема такого авто

    // ---- ціна літра $2,00 ----
    o = calculate(cat, "15000", 4, 5, 200);
    CHECK_EQ(o.rows[0].car->name, std::string("Авто Б"));
    CHECK_EQ(o.rows[0].k.fuel, 180000LL);
    CHECK_EQ(o.rows[0].k.total(), 305000LL);
    CHECK_EQ(o.rows[1].k.fuel, 300000LL);
    CHECK_EQ(o.rows[1].k.total(), 445000LL);
    CHECK_EQ(o.rows[0].k.insurance, 15000LL);  // інші статті не змінились
    CHECK_EQ(o.rows[1].k.service, 60000LL);

    // ---- порядок залежить від сум: ТО авто Б = $1 000 ----
    Catalog c2 = load(replaceOnce(base, "\"service\": 300", "\"service\": 1000"));
    o = calculate(c2, "0", 4, 5, 140);
    CHECK_EQ(o.rows[0].car->name, std::string("Авто А"));  // $1 450 проти $1 950
    CHECK_EQ(o.rows[0].k.total(), 145000LL);
    CHECK_EQ(o.rows[1].k.total(), 195000LL);
    o = calculate(c2, "15000", 4, 5, 140);
    CHECK_EQ(o.rows[0].car->name, std::string("Авто Б"));  // $3 210 проти $3 550
    CHECK_EQ(o.rows[0].k.total(), 321000LL);
    CHECK_EQ(o.rows[1].k.total(), 355000LL);

    // ---- однакові суми: показані обидва, порядок вибору збережено ----
    std::string tieJson = replaceOnce(base, "{ \"id\": 4,", "{ \"id\": 7, \"name\": \"Авто А-копія\", \"price\": 7000, \"l100\": 10, \"insurance\": 150, \"service\": 600, \"tax\": 0, \"depr_pct\": 10 },\n    { \"id\": 4,");
    Catalog c3 = load(tieJson);
    o = calculate(c3, "15000", 7, 4, 140);
    CHECK(o.tie && o.rows.size() == 2);
    CHECK_EQ(o.rows[0].car->name, std::string("Авто А-копія"));
    CHECK_EQ(o.rows[1].car->name, std::string("Авто А"));
    o = calculate(c3, "15000", 4, 7, 140);
    CHECK_EQ(o.rows[0].car->name, std::string("Авто А"));

    // ---- «Мрія викладача» ----
    o = calculate(cat, "15000", 6, 5, 140);
    CHECK(o.error.empty());
    CHECK_EQ(o.rows[1].car->id, 6);
    CHECK_EQ(o.rows[1].k.depreciation, 5LL);        // $0,05
    CHECK_EQ(o.rows[1].k.total(), 285005LL);        // $2 850,05
    CHECK_EQ(o.rows[0].car->name, std::string("Авто Б"));
    CHECK_EQ(o.noteTitle, std::string("ТЕСТ «МРІЯ ВИКЛАДАЧА»"));
    CHECK_EQ(o.noteHead, std::string("Дешеве авто не завжди дешево коштує"));
    CHECK(o.noteBody.find("$0,05") != std::string::npos);
    CHECK(o.noteBody.find("$2\xC2\xA0" "850,05") != std::string::npos);
    CHECK(o.noteBody.find("Авто Б за $8\xC2\xA0" "000") != std::string::npos);
    CHECK(o.noteBody.find("$340,05") != std::string::npos);
    CHECK_EQ(cat.find(6)->img, std::string("dream.jpg"));  // фото «Мрії» підхоплено з довідника
    CHECK_EQ(o.noteImg, std::string("dream.jpg"));         // і передається у висновок
    CHECK_EQ(carPhoto(*cat.find(6)), std::string("dream.jpg"));
    CHECK(carPhoto(*cat.find(4)).empty());                 // Авто А — без фото
    CHECK(o.noteBody.find("це баг") != std::string::npos);
    CHECK(o.noteBody.find("бізнес-ідею") != std::string::npos);
    // порядок вибору не впливає: Мрія першою або другою — той самий висновок
    CalcOutcome o2 = calculate(cat, "15000", 5, 6, 140);
    CHECK_EQ(o2.noteBody, o.noteBody);
    // зі звичайною парою висновок «Мрії» не з'являється
    CHECK(calculate(cat, "15000", 4, 5, 140).noteTitle.find("МРІЯ") == std::string::npos);
    CHECK(calculate(cat, "15000", 4, 5, 140).noteImg.empty());

    // ---- округлення до центів: пів цента — вгору ----
    std::string rJson = replaceOnce(base, "\"fuel_price\": 1.40", "\"fuel_price\": 0.50");
    rJson = replaceOnce(rJson, "{ \"id\": 4,", "{ \"id\": 8, \"name\": \"R1\", \"price\": 0.50, \"l100\": 1, \"insurance\": 0, \"service\": 0, \"tax\": 0, \"depr_pct\": 1 },\n"
                                                "    { \"id\": 9, \"name\": \"R2\", \"price\": 0.49, \"l100\": 0.99, \"insurance\": 0, \"service\": 0, \"tax\": 0, \"depr_pct\": 1 },\n    { \"id\": 4,");
    Catalog c4 = load(rJson);
    o = calculate(c4, "1", 8, 9, 50);
    const CalcRow* r1 = nullptr;
    const CalcRow* r2 = nullptr;
    for (const CalcRow& r : o.rows) {
        if (r.car->id == 8) r1 = &r;
        if (r.car->id == 9) r2 = &r;
    }
    CHECK(r1 && r2);
    if (r1 && r2) {
        CHECK_EQ(r1->k.fuel, 1LL);          // 0,5 цента -> 1 цент
        CHECK_EQ(r1->k.depreciation, 1LL);  // 0,5 цента -> 1 цент
        CHECK_EQ(r1->k.total(), 2LL);
        CHECK_EQ(r2->k.fuel, 0LL);          // 0,495 цента -> 0
        CHECK_EQ(r2->k.depreciation, 0LL);  // 0,49 цента -> 0
        CHECK_EQ(r2->k.total(), 0LL);
    }

    // ---- довідник: некоректні дані відхиляються ----
    CHECK(loadErr(replaceOnce(base, "\"l100\": 10,", "\"l100\": -1,")).find("l100") != std::string::npos);
    CHECK(loadErr(replaceOnce(base, "\"price\": 7000", "\"price\": -5")).find("price") != std::string::npos);
    CHECK(!loadErr(replaceOnce(base, "\"price\": 7000", "\"price\": \"дев'ять\"")).empty());
    CHECK(!loadErr(replaceOnce(base, "\"id\": 5,", "\"id\": 4,")).empty());       // дубль id
    CHECK(!loadErr(replaceOnce(base, "\"fuel_price\": 1.40", "\"fuel_price\": 0")).empty());
    CHECK(!loadErr(replaceOnce(base, "\"depr_pct\": 10 }", "\"depr_pct\": 150 }")).empty());
    CHECK(!loadErr("{ це не json").empty());
    CHECK(!loadErr("{}").empty());

    // ---- підбір: за замовчуванням 96/93/91 ----
    Prefs p;
    CHECK_EQ(score(*cat.find(1), p), 96);
    CHECK_EQ(score(*cat.find(2), p), 93);
    CHECK_EQ(score(*cat.find(3), p), 91);
    p.gear = 1;  // «Автомат»: усі три авто — механіка
    CHECK_EQ(score(*cat.find(1), p), 86);

    // ---- стан між запусками ----
    SavedState s;
    s.kmText = "7000";
    s.a = 5;
    s.b = 6;
    s.fuelCents = 200;
    s.fuelDate = "2026-11-28";
    s.saved = {1, 3};
    s.compare = {2};
    SavedState t = parseState(serializeState(s));
    CHECK(t.kmText == "7000" && t.a == 5 && t.b == 6 && t.fuelCents == 200 && t.fuelDate == "2026-11-28");
    CHECK(t.saved == std::set<int>({1, 3}) && t.compare == std::set<int>({2}) && t.hasLists);
    SavedState junk = parseState("km=zzz\n=\nfuel=-5\nsaved=1,abc,,3\nпросто сміття\n");
    CHECK(junk.fuelCents == 0 && junk.saved == std::set<int>({1, 3}));

    // ---- пошук за маркою й моделлю ----
    {
        Catalog c = load(CATALOG_EMBEDDED);
        CHECK(c.cars.size() >= 30);
        CHECK(searchKey("Škoda Mégane CX-5") == "skoda megane cx 5");
        CHECK(searchKey("ТОЙОТА Ї") == "тойота ї");
        std::vector<const Car*> r = searchCars(c, "toyota", 10);
        CHECK(r.size() == 4);
        for (const Car* x : r) CHECK(x->name.find("Toyota") == 0);
        r = searchCars(c, "  skoda  fab ", 10);
        CHECK(r.size() == 1 && r[0]->id == 2);
        r = searchCars(c, "cx5", 10);
        CHECK(r.size() == 1 && r[0]->name == "Mazda CX-5");
        r = searchCars(c, "golf 2012", 10);
        CHECK(r.size() == 1 && r[0]->id == 1);
        CHECK(searchCars(c, "авто", 10).empty());  // демо-авто без сторінки не шукаються
        CHECK(searchCars(c, "", 10).empty() && searchCars(c, "a", 3).size() == 3);
        r = searchCars(c, "focus", 10);
        CHECK(r.size() == 1 && !r[0]->wiki.empty());
    }
}