// Tally-Empfänger Variante A: Gehäuse, Deckel, Diffusor, Tasterknopf
// Maße in mm. Koordinaten: X = links -> rechts (von vorne gesehen),
// Y = vorne (Publikum) -> hinten (Kamerafrau/-mann), Z = unten -> oben.
//
// Export einzelner Teile:  openscad -D 'PART="body"' -o body.stl tally-a.scad
// PART: "body" | "lid" | "diffusor" | "knob" | "assembly" | "modules" | "plate"
// Alle Maße mit "MESSEN" am echten Teil prüfen, dann hier ändern.

PART = "assembly";
CLOSURE = "screws";        // "screws" (M2-Einschmelzmuttern, empfohlen) | "snap" (Schnapphaken)
EXPLODE = 0;               // >0 zieht Deckel und Diffusor in der Ansicht auseinander

$fn = 40;
e = 0.01;

// ---------- Gehäuse ----------
W = 76; D = 41; H = 40;    // Unterteil; mit Deckel 42 hoch
WALL = 2; FLOOR = 2; LID_T = 2;
R = 3;                     // Radius senkrechte Kanten
CHAMF = 0.6;               // Fase Unterkante

// ---------- Module (echte Maße) ----------
BAT = [68, 11, 36];        // LiPo 3000 mAh, hochkant  MESSEN
BAT_CLR = 0.6;             // Luft je Seite (Pouch wächst)
PART_Y = 10;               // Trennwand Lichtkammer / Akku (Vorderkante)
PART_T = 2.5;
BAT_Y0 = PART_Y + PART_T;  // 12.5, Akkuschacht beginnt
BAT_Y1 = BAT_Y0 + BAT[1] + 2*BAT_CLR;

PCB = [70, 1.6, 30];       // Lochraster 3 x 7 cm, 24 x 10 Löcher
PCB_X = (W - PCB[0]) / 2;  // 3
PCB_Y = 30.5;              // Vorderseite der Platine
PCB_Z = 3;                 // Unterkante
SLOT_W = 1.7;              // Nutbreite (Platine 1,6)
SLOT_GAP = 0.4;            // Luft Plattenkante -> Nutgrund

XIAO = [21, 1.2, 17.8];    // flach auf der Vorderseite, USB-C links
XIAO_CX = 16.4; XIAO_CZ = 19.3;
CHG = [28, 1.2, 17];       // TP4056 USB-C, auf 1 mm Schaumband
CHG_Z0 = 18;               // steht 2 mm über die Plattenoberkante
BOOST = [22, 3, 11];
USBC = [8.94, 3.26];       // Buchse (Breite, Höhe)
USB_HOLE = [10.0, 4.4];    // Wanddurchbruch hochkant (Z x Y)
XIAO_USB_Y = PCB_Y - XIAO[1] - USBC[1]/2;          // 27.7
CHG_USB_Y  = PCB_Y - 1 - CHG[1] - USBC[1]/2;       // 26.7
CHG_USB_Z  = CHG_Z0 + CHG[2]/2;                     // 26.5

OLED = [28.7, 4.1, 27.8];  // Modul (B x T x H), um 180° gedreht, Pins unten
OLED_WIN = [23, 12];       // Fenster
OLED_WIN_C = [22.15, 17];  // Fenstermitte X, Z
OLED_WIN_DZ = -3.4;        // Fenster liegt so weit unter Modulmitte  MESSEN
OLED_HOLE_DX = 23.5;       // Lochabstand Eckbohrungen  MESSEN
OLED_HOLE_DZ = 23.8;
OLED_HOLE_D = 2.0;
OLED_GLASS_T = 1.8;        // Glas + Klebeband bis zur Platine  MESSEN

DIAL_C = [45.4, 12.9];     // Achse Drehschalter (Spalte 15,5 / Reihe 7,5)
DIAL_BODY = [10, 6.8, 10]; // ERD216RSZ, Höhe über Platine  MESSEN
KNOB_D = 11; KNOB_H = 4;   // Knopf aus hardware/drehschalter
MULDE_D = 13;
RING_POCKET = [22, 1.2];   // Tasche für den Skalenring
COLLAR_D = 23;
COLLAR = max(0, KNOB_H + 0.3 - (WALL + (D - WALL) - (PCB_Y + PCB[1] + DIAL_BODY[1])));

LED_BACK = [61, 29];       // Rück-LED X, Z; Fenster Ø5, LED 5 x 5
STRIP = [56, 2.2, 10];     // 8 x WS2812B vom 144/m-Streifen
STRIP_Z = 28;

ANT = [37.4, 0.3, 17.5];   // FPC-Antenne unter dem Deckel
ANT_X = 8.5; ANT_Y = 20.5;

BTN = [60, 33.9];          // Taster 6 x 6 im Deckel (X, Y)
BTN_H = 4.3;               // Bauhöhe 6x6-Taster inkl. Stößel  MESSEN
SW = [3.6, 8.6, 4];        // Schiebeschalter (Y, Z, Tiefe X)  MESSEN
SW_C = [35.6, 22];         // Lage rechts: Y, Z
SW_SLOT = [2.2, 5.0];      // Durchbruch für den Hebel (Y x Z)

// ---------- Diffusor ----------
WIN_W = 62;                // Lichtfenster
WIN_Z0 = 27;               // Unterkante Fenster
DIF_T = 2;                 // opal PETG / Acryl
DIF_TOP = 8;               // so weit läuft er über die Oberkante
WING = 1;                  // Seitenflügel hinter der Front
CL = 0.2;                  // Passungsluft

// ---------- Verschraubung ----------
INS_D = 3.2; INS_L = 4.0;  // Einschmelzmutter M2 (kurz, Ø3,6 x 3)  Loch Ø3,2
SCREW_D = 2.4; SCREW_HEAD = 4.2;   // M2 x 6, Senkkopf (DIN 965)
BOSS_R = 2.8; BOSS_Z0 = 33;
BOSSES = [[3.9, 6.3], [W-3.9, 6.3], [4.7, 36.3], [W-4.7, 36.3]];

TRIPOD_D = 8.1; TRIPOD_L = 7.0;    // 1/4"-20 kurz (CNC Kitchen 6,4 mm, Ø8,7)
TRIPOD_C = [W/2, 6.3];

// ---------- Hilfen ----------
module rbox(s, r = R, ch = 0) {
    // Quader mit gerundeten senkrechten Kanten, optional Fase unten
    hull() for (x = [r, s[0]-r], y = [r, s[1]-r]) translate([x, y, 0]) {
        if (ch > 0) {
            cylinder(r1 = r - ch, r2 = r, h = ch);
            translate([0, 0, ch]) cylinder(r = r, h = s[2] - ch);
        } else cylinder(r = r, h = s[2]);
    }
}
module rrect_y(w, h, r, t) {   // gerundetes Rechteck in XZ, Dicke t entlang Y
    rotate([-90, 0, 0]) linear_extrude(t)
        offset(r) square([w - 2*r, h - 2*r], center = true);
}
module rrect_x(w, h, r, t) {   // in YZ, Dicke t entlang X
    rotate([0, 90, 0]) linear_extrude(t)
        offset(r) square([h - 2*r, w - 2*r], center = true);
}

// ---------- Unterteil ----------
module boss(c) {
    translate([c[0], c[1], BOSS_Z0]) cylinder(r = BOSS_R, h = H - BOSS_Z0);
    // 40°-Stütze zur nächsten Wand, druckt ohne Support
    wx = c[0] < W/2 ? WALL : W - WALL - 0.5;
    hull() {
        translate([c[0], c[1], BOSS_Z0]) cylinder(r = BOSS_R, h = e);
        translate([wx, c[1] - BOSS_R, BOSS_Z0 - 6]) cube([0.5, 2*BOSS_R, e]);
    }
}

module body_solid() {
    difference() {
        rbox([W, D, H], R, CHAMF);
        translate([WALL, WALL, FLOOR]) rbox([W - 2*WALL, D - 2*WALL, H], R - WALL + 0.5);
    }
    // Trennwand Lichtkammer/Akku (trägt vorne die Lichtleiste)
    translate([WALL - e, PART_Y, 0]) cube([W - 2*WALL + 2*e, PART_T, H - 2]);
    // Dom für 1/4"-Gewinde
    translate([TRIPOD_C[0] - 7, WALL - e, 0]) cube([14, PART_Y - WALL + 2*e, TRIPOD_L + 2]);
    // Akku: seitliche Führungsrippen und hinterer Anschlag
    bx0 = (W - BAT[0])/2 - BAT_CLR;   // Innenkante der Rippen
    for (x = [[WALL - e, bx0], [W - bx0, W - WALL + e]])
        translate([x[0], BAT_Y0 + 2, FLOOR - e]) cube([x[1] - x[0], BAT[1] - 2, 28]);
    translate([WALL, BAT_Y1, FLOOR - e]) cube([W - 2*WALL, 1.2, 5]);
    // Innenleisten mit Führungsnuten für die Platine
    rail_y0 = PCB_Y - (SLOT_W - PCB[1])/2 - 0.9;   // vordere Wange nur 0,9 (Ladeplatine davor)
    translate([WALL - e, rail_y0, FLOOR - e]) cube([PCB_X - SLOT_GAP + 2.1 - WALL + e, SLOT_W + 2.1, H - FLOOR + e]);
    translate([W - PCB_X - 1.7, rail_y0, FLOOR - e]) cube([PCB_X + 1.7 - WALL + e, SLOT_W + 2.1, H - FLOOR + e]);
    // Schiebeschalter-Rahmen (rechte Wand)
    translate([W - WALL - SW[2] - 0.6, PCB_Y + PCB[1] + 1.2, SW_C[1] - SW[1]/2 - 1.2])
        cube([SW[2] + 0.6 + e, D - WALL - (PCB_Y + PCB[1] + 1.2) + e, SW[1] + 2.4]);
    // Führung für die Diffusor-Flügel
    // (bis an die Seitenwand, damit sie auch ohne Schraubdome halten)
    for (x = [[WALL - e, (W - WIN_W)/2 + 0.8], [(W + WIN_W)/2 - 0.8, W - WALL + e]])
        translate([x[0], WALL + 1.4, FLOOR - e]) cube([x[1] - x[0], 1.2, H - FLOOR + e]);
    // OLED: Abstandshalter + Stifte an der Rückwand
    oc = [OLED_WIN_C[0], OLED_WIN_C[1] - OLED_WIN_DZ];
    for (dx = [-1, 1], dz = [-1, 1])
        translate([oc[0] + dx*OLED_HOLE_DX/2, D - WALL + e, oc[1] + dz*OLED_HOLE_DZ/2]) rotate([90, 0, 0]) {
            cylinder(d = 4, h = OLED_GLASS_T + e);
            cylinder(d = OLED_HOLE_D - 0.3, h = OLED_GLASS_T + 1.6 + 1.0, $fn = 16);
        }
    // Kragen um die Mulde, falls der Knopf sonst nicht versenkt sitzt
    if (COLLAR > 0)
        translate([DIAL_C[0], D - e, DIAL_C[1]]) rotate([-90, 0, 0]) cylinder(d = COLLAR_D, h = COLLAR + e, $fn = 80);
    if (CLOSURE == "screws") for (c = BOSSES) boss(c);
}

module body() {
    difference() {
        body_solid();
        // Lichtfenster vorne, oben offen, mit Schlitz für die Flügel
        translate([(W - WIN_W)/2 - CL, -1, WIN_Z0]) cube([WIN_W + 2*CL, WALL + 1 + e, H]);
        translate([(W - WIN_W)/2 - WING - CL, WALL - e, WIN_Z0]) cube([WIN_W + 2*WING + 2*CL, 1.4 + 2*e, H]);
        // Nuten für die Platine
        for (x = [PCB_X - SLOT_GAP, W - PCB_X - 1.7])
            translate([x, PCB_Y - (SLOT_W - PCB[1])/2, PCB_Z]) cube([2.1, SLOT_W, H]);
        // 1/4"-Einschmelzgewinde von unten
        translate([TRIPOD_C[0], TRIPOD_C[1], -e]) cylinder(d = TRIPOD_D, h = TRIPOD_L, $fn = 60);
        translate([TRIPOD_C[0], TRIPOD_C[1], -e]) cylinder(d1 = TRIPOD_D + 1.2, d2 = TRIPOD_D, h = 0.6, $fn = 60);
        // USB-C links (XIAO) und rechts (Laden), hochkant
        translate([-e, XIAO_USB_Y, XIAO_CZ]) rrect_x(USB_HOLE[1], USB_HOLE[0], 1.4, WALL + 0.5);
        translate([W - WALL - 1, CHG_USB_Y, CHG_USB_Z]) rrect_x(USB_HOLE[1], USB_HOLE[0], 1.4, WALL + 2);
        // Schiebeschalter: Hebelschlitz + Tasche für den Körper
        translate([W - WALL - 1, SW_C[0], SW_C[1]]) rrect_x(SW_SLOT[0], SW_SLOT[1], 0.6, WALL + 2);
        translate([W - WALL - SW[2] - 1, SW_C[0] - SW[0]/2 - 0.15, SW_C[1] - SW[1]/2 - 0.15])
            cube([SW[2] + 1 + e, SW[0] + 0.3, SW[1] + 0.3]);
        // OLED-Fenster
        translate([OLED_WIN_C[0], D - WALL - 1, OLED_WIN_C[1]]) rrect_y(OLED_WIN[0], OLED_WIN[1], 1, WALL + 2);
        // Mulde + Achsloch + Skalentasche
        translate([DIAL_C[0], D - WALL - 1, DIAL_C[1]]) rotate([-90, 0, 0]) {
            cylinder(d = MULDE_D, h = WALL + COLLAR + 2, $fn = 64);
        }
        translate([DIAL_C[0], D + COLLAR - RING_POCKET[1], DIAL_C[1]]) rotate([-90, 0, 0])
            cylinder(d = RING_POCKET[0], h = RING_POCKET[1] + 1, $fn = 96);
        // Rück-LED
        translate([LED_BACK[0], D - WALL - 1, LED_BACK[1]]) rotate([-90, 0, 0]) cylinder(d = 5, h = WALL + 2);
        translate([LED_BACK[0] - 2.8, D - WALL - 1, LED_BACK[1] - 2.8]) cube([5.6, 1.6, 5.6]);
        // Einschmelzmuttern Deckel
        if (CLOSURE == "screws") for (c = BOSSES)
            translate([c[0], c[1], H - INS_L - 1]) cylinder(d = INS_D, h = INS_L + 1 + e);
        // Rastfenster für die Schnapphaken
        if (CLOSURE == "snap") for (p = SNAPS)
            translate([p[0] < W/2 ? WALL - 0.8 : W - WALL - e, p[1] - 3.5, H - 5.6]) cube([0.8 + e, 7, 1.6]);
    }
}

// ---------- Deckel ----------
SNAPS = [[WALL + 0.2, 6], [WALL + 0.2, 36], [W - WALL - 0.2, 6], [W - WALL - 0.2, 36]];

module lid() {
    difference() {
        union() {
            translate([0, 0, H]) rbox([W, D, LID_T], R);
            // Zapfen drücken die Platine in die Nuten
            for (x = [PCB_X - SLOT_GAP + 0.25, W - PCB_X - 1.7 + 0.25])
                translate([x, PCB_Y - (SLOT_W - PCB[1])/2 + 0.15, PCB_Z + PCB[2] + 0.3])
                    cube([1.6, SLOT_W - 0.3, H - PCB_Z - PCB[2] - 0.3 + e]);
            // Fassung für den 6x6-Taster
            translate([BTN[0], BTN[1], H - 4.5]) difference() {
                translate([-4.85, -4.85, 0]) cube([9.7, 9.7, 4.5 + e]);
                translate([-3.15, -3.15, -e]) cube([6.3, 6.3, 5]);
                translate([0, 0, 4.5 - 0.9]) cylinder(d = 7.9, h = 1);
            }
            if (CLOSURE == "snap") for (p = SNAPS) snap_hook(p);
        }
        // Aussparung für den Diffusor (oben schmal, darunter Flansch)
        translate([(W - WIN_W)/2 - CL, -1, H + 1]) cube([WIN_W + 2*CL, DIF_TOP + 1 + CL, LID_T]);
        translate([(W - WIN_W)/2 - WING - CL, -1, H - e]) cube([WIN_W + 2*WING + 2*CL, DIF_TOP + 1.5, 1 + 2*e]);
        // Tasterloch
        translate([BTN[0], BTN[1], H - 1]) cylinder(d = 6.4, h = LID_T + 2);
        // Antennenmulde 0,3 mm als Klebehilfe
        translate([ANT_X - 0.3, ANT_Y - 0.3, H - e]) cube([ANT[0] + 0.6, ANT[2] + 0.6, 0.3]);
        if (CLOSURE == "screws") for (c = BOSSES) translate([c[0], c[1], H - 1]) {
            cylinder(d = SCREW_D, h = LID_T + 2);
            translate([0, 0, 1 + LID_T - 1.0]) cylinder(d1 = SCREW_D, d2 = SCREW_HEAD, h = 1.0 + e);
        }
        if (CLOSURE == "snap") for (p = [[0, 6], [W, 6]])  // Hebelschlitz zum Öffnen vorne
            translate([p[0] - 1, p[1] - 3, H + LID_T - 0.6]) cube([2, 6, 1]);
    }
}

module snap_hook(p) {
    s = p[0] < W/2 ? 1 : -1;
    translate([p[0] + (s > 0 ? 0 : -1.2), p[1] - 3, H - 6]) {
        cube([1.2, 6, 6 + e]);
        // Rastnase, unten angeschrägt
        translate([s > 0 ? 0 : 1.2, 0, 0.6]) hull() {
            translate([s > 0 ? -0.7 : 0, 0, 0.6]) cube([0.7, 6, 0.8]);
            translate([s > 0 ? -e : 0, 0, 0]) cube([e, 6, 2]);
        }
    }
}

// ---------- Diffusor (opal / transparent PETG, Sichtseite nach unten drucken) ----------
module diffusor() {
    x0 = (W - WIN_W)/2;
    translate([x0, 0, WIN_Z0 + CL]) cube([WIN_W, DIF_T, H + LID_T - WIN_Z0 - CL]);             // Frontschenkel
    translate([x0 - WING + CL, DIF_T + 0.15, WIN_Z0 + CL]) cube([WIN_W + 2*WING - 2*CL, 1.1, H - WIN_Z0 - CL]); // Flügel
    translate([x0, 0, H]) cube([WIN_W, DIF_TOP, LID_T]);                                       // über die Oberkante
    translate([x0 - WING + CL, 0, H]) cube([WIN_W + 2*WING - 2*CL, DIF_TOP + 0.5, 1 - CL]);  // Flansch unter dem Deckel
}

// ---------- Tasterknopf ----------
module knob() {
    cylinder(d = 7.5, h = 0.8);
    cylinder(d = 6.0, h = 0.8 + LID_T + 1.5);
}

// ---------- Platzhalter der Module (nur Ansicht/Kollisionsprüfung) ----------
module modules(sel = -1, lid_dz = 0) {
    // sel >= 0 zeigt nur ein Modul (für die Kollisionsprüfung)
    if (sel < 0 || sel == 0) color("#2b2e33") translate([(W - BAT[0])/2, BAT_Y0 + BAT_CLR, FLOOR]) cube(BAT);
    if (sel < 0 || sel == 1) color("#1f7a3e") translate([PCB_X, PCB_Y, PCB_Z]) cube(PCB);
    if (sel < 0 || sel == 2) color("#c9ccd0") translate([XIAO_CX - XIAO[0]/2, PCB_Y - XIAO[1], XIAO_CZ - XIAO[2]/2]) cube(XIAO);
    if (sel < 0 || sel == 3) color("#9aa0a6") translate([XIAO_CX - XIAO[0]/2 - 1, XIAO_USB_Y - USBC[1]/2, XIAO_CZ - USBC[0]/2]) cube([7.3, USBC[1], USBC[0]]);
    if (sel < 0 || sel == 4) color("#2850a0") translate([PCB_X + PCB[0] - CHG[0], PCB_Y - 1 - CHG[1], CHG_Z0]) cube(CHG);
    if (sel < 0 || sel == 5) color("#9aa0a6") translate([PCB_X + PCB[0] - 7.3 + 0.5, CHG_USB_Y - USBC[1]/2, CHG_USB_Z - USBC[0]/2]) cube([7.3, USBC[1], USBC[0]]);
    if (sel < 0 || sel == 6) color("#3a7a50") translate([PCB_X + PCB[0] - BOOST[0], PCB_Y - 1 - BOOST[1], PCB_Z]) cube(BOOST);
    if (sel < 0 || sel == 7) color("#2a4fa8") translate([OLED_WIN_C[0] - OLED[0]/2, D - WALL - OLED[1], OLED_WIN_C[1] - OLED_WIN_DZ - OLED[2]/2]) cube(OLED);
    if (sel < 0 || sel == 8) color("#3060c0") translate([DIAL_C[0] - 5, PCB_Y + PCB[1], DIAL_C[1] - 5]) cube(DIAL_BODY);
    if (sel < 0 || sel == 9) color("white") translate([DIAL_C[0], PCB_Y + PCB[1] + DIAL_BODY[1], DIAL_C[1]]) rotate([-90, 0, 0]) cylinder(d = KNOB_D, h = D + COLLAR - (PCB_Y + PCB[1] + DIAL_BODY[1]) + 0.3 - 0.3);
    if (sel < 0 || sel == 10) color("#eeeeee") translate([LED_BACK[0] - 2.5, D - WALL - 1.6 - 0.2, LED_BACK[1] - 2.5]) cube([5, 1.6, 5]);
    if (sel < 0 || sel == 11) color("#e0262f") translate([(W - STRIP[0])/2, PART_Y - STRIP[1], STRIP_Z]) cube(STRIP);
    if (sel < 0 || sel == 12) color("#222") translate([W - WALL - SW[2], SW_C[0] - SW[0]/2, SW_C[1] - SW[1]/2]) cube([SW[2], SW[0], SW[1]]);
    if (sel < 0 || sel == 13) color("#c8a24a") translate([TRIPOD_C[0], TRIPOD_C[1], 0.3]) cylinder(d = 8.7, h = 6.4);
    if (sel < 0 || sel == 14) translate([0, 0, lid_dz]) color("#d9a441") translate([ANT_X, ANT_Y, H - ANT[1] - 0.05]) cube([ANT[0], ANT[2], ANT[1]]);
    if (sel < 0 || sel == 15) translate([0, 0, lid_dz]) color("#222") translate([BTN[0] - 3, BTN[1] - 3, H - 0.8 - BTN_H]) cube([6, 6, BTN_H]);
}
N_MODULES = 16;

// ---------- Ausgabe ----------
if (PART == "body") body();
if (PART == "lid") translate([0, D, H + LID_T]) rotate([180, 0, 0]) lid();
if (PART == "diffusor") translate([0, H + LID_T, 0]) rotate([90, 0, 0]) diffusor();
if (PART == "knob") knob();
if (PART == "modules") modules();
if (PART == "lid_in_place") lid();
if (PART == "diffusor_in_place") diffusor();
if (PART == "assembly") {
    color("#3b3f45") body();
    color("#4a4f57", 0.9) translate([0, 0, EXPLODE]) lid();
    color("#f3dede", 0.85) translate([0, -EXPLODE*0.6, EXPLODE*0.6]) diffusor();
    color("#222") translate([BTN[0], BTN[1], H - 0.8 + EXPLODE]) knob();
    modules(lid_dz = EXPLODE);
}
// Kollisionsprüfung: jedes Modul gegen alle Druckteile, Ergebnis muss leer sein
CHK = 0;
if (PART == "check") intersection() {
    union() { body(); lid(); diffusor(); }
    modules(CHK);
}

// Ansicht ohne Deckel
if (PART == "open") {
    color("#3b3f45") body();
    color("#f3dede", 0.85) diffusor();
    modules(lid_dz = 30);
}
// Längsschnitt durch die Achse des Drehschalters (Ansicht von links)
SECTION_X = DIAL_C[0];
module cutter() translate([-1, -10, -10]) cube([SECTION_X + 1, D + 20, H + 20]);
if (PART == "section") {
    color("#3b3f45") intersection() { body(); cutter(); }
    color("#4a4f57") intersection() { lid(); cutter(); }
    color("#f3dede") intersection() { diffusor(); cutter(); }
    for (i = [0 : N_MODULES - 1]) intersection() { modules(i); cutter(); }
}
MOD = 0;
if (PART == "mod") modules(MOD);
