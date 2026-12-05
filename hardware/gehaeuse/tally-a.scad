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


LED_BACK = [61, 29];       // Rück-LED X, Z; Fenster Ø5, LED 5 x 5
STRIP = [56, 2.2, 10];     // 8 x WS2812B vom 144/m-Streifen
STRIP_Z = 28;

ANT = [37.4, 0.3, 17.5];   // FPC-Antenne unter dem Deckel
ANT_X = 8.5; ANT_Y = 20.5;

// Taster 6 x 6 auf der Platinen-Rückseite (Spalte 16, Reihe 7,5), Knopf
// durch die Rückwand, 0,5 mm versenkt. Ein/Aus, Nummer und Pairing.
BTN_C = [46.9, 12.9];      // Mitte X, Z
BTN_H = 4.3;               // Bauhöhe 6x6-Taster inkl. Stößel  MESSEN
BTN_HOLE = 6.6;            // Öffnung in der Rückwand
KNOB_Y0 = PCB_Y + PCB[1] + BTN_H + 0.2;  // Knopfunterseite, 0,2 mm über dem Stößel
KNOB_BASE = [8, D - WALL - 0.2 - KNOB_Y0];  // Kragen innen (Ø, Höhe)
KNOB_L = D - 0.5 - KNOB_Y0;                // Gesamtlänge, endet 0,5 mm unter der Wand

// Ein/Aus: Schiebeschalter 1P2T des Nutzers (12,7 x 6,6, Schiebeknopf 5 mm,
// Lötfahnen 6,8 mm) liegt hinter der Platine an der rechten Wand, Knopf
// durch einen Schlitz in der Seitenwand. Mit Litzen verdrahtet, nicht auf
// der Platine (Fahnen passen nicht ins Lochraster).
SW_BODY = [8.2, 6.6, 12.7];  // X (Höhe ohne Knopf), Y, Z  MESSEN
SW_PINS = 6.8;               // Lötfahnen
SW_KNOB = [5, 3.0, 3.0];     // Knopf: Länge, Breite Y, Breite Z  MESSEN
SW_TRAVEL = 4;               // Schiebeweg (Z)  MESSEN
SW_GAP = 1.6;                // Abstand Gehäuse -> Wand innen, Knopf steht so 1,4 mm vor
SW_C = [D - WALL - 0.1 - SW_BODY[1]/2, 15];  // Mitte Y, Z
SW_X1 = W - WALL - SW_GAP;   // Schalterfront (Knopfseite)
SW_X0 = SW_X1 - SW_BODY[0];

// ---------- Beschriftung der USB-Buchsen (vertieft, mit Lackstift ausmalen) ----------
LABEL_CHG  = true;          // Blitz neben der Ladebuchse (rechts)
LABEL_DATA = true;          // "</>" neben der XIAO-Buchse (links), false = ohne
LABEL_D = 0.5;              // Tiefe
LABEL_H = 4;                // Höhe des Symbols
LABEL_STROKE = 0.7;         // Strichbreite "</>"
LABEL_GAP = 6.2;            // Abstand Symbolmitte -> Buchsenmitte (Richtung vorne)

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
// ARRI-Pin-Lock (1/4"-20): 2 Passstifte Ø3 auf Lochkreis Ø10,4, Loch Ø3 E7,
// mindestens 5,2 tief (ARRI "Pin-Lock Standard"). Stifte links/rechts vom Gewinde.
ARRI_PINS = true;
ARRI_PCD = 10.4;            // Lochkreis
ARRI_PIN_D = 3.0;           // gedruckt Ø3 als Führung, nach dem Einschmelzen mit Ø3 aufbohren:
                            // der Einsatz (Ø8,7) ragt ca. 0,7 mm in die Löcher, das Messing wird mitgebohrt
ARRI_PIN_L = 6;             // Tiefe (min. 5,2)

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
// Symbole in 2D, LABEL_H hoch, um (0,0) zentriert
module sym_bolt() {
    k = LABEL_H / 4;
    scale(k) polygon([[0.5, 2], [-1.2, -0.25], [-0.1, -0.25], [-0.5, -2], [1.2, 0.45], [0.1, 0.45]]);
}
module sym_stroke(p, q) { hull() { translate(p) circle(d = LABEL_STROKE, $fn = 16); translate(q) circle(d = LABEL_STROKE, $fn = 16); } }
module sym_code() {
    k = LABEL_H / 4;
    sym_stroke([-1.5*k, 1.3*k], [-2.7*k, 0]); sym_stroke([-2.7*k, 0], [-1.5*k, -1.3*k]);
    sym_stroke([-0.55*k, -1.75*k], [0.55*k, 1.75*k]);
    sym_stroke([1.5*k, 1.3*k], [2.7*k, 0]); sym_stroke([2.7*k, 0], [1.5*k, -1.3*k]);
}
// in eine Seitenwand vertiefen; right=true: Wand bei X = W (von außen lesbar)
module engrave_side(right, y, z) {
    if (right)
        translate([W - LABEL_D, y, z]) rotate([90, 0, 90]) linear_extrude(LABEL_D + 1) children();
    else
        translate([LABEL_D, y, z]) rotate([90, 0, -90]) linear_extrude(LABEL_D + 1) children();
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
    translate([TRIPOD_C[0] - 9, WALL - e, 0]) cube([18, PART_Y - WALL + 2*e, TRIPOD_L + 2]);
    // Akku: seitliche Führungsrippen und hinterer Anschlag
    bx0 = (W - BAT[0])/2 - BAT_CLR;   // Innenkante der Rippen
    for (x = [[WALL - e, bx0], [W - bx0, W - WALL + e]])
        translate([x[0], BAT_Y0 + 2, FLOOR - e]) cube([x[1] - x[0], BAT[1] - 2, 28]);
    translate([WALL, BAT_Y1, FLOOR - e]) cube([W - 2*WALL, 1.2, 5]);
    // Innenleisten mit Führungsnuten für die Platine
    rail_y0 = PCB_Y - (SLOT_W - PCB[1])/2 - 0.9;   // vordere Wange nur 0,9 (Ladeplatine davor)
    translate([WALL - e, rail_y0, FLOOR - e]) cube([PCB_X - SLOT_GAP + 2.1 - WALL + e, SLOT_W + 2.1, H - FLOOR + e]);
    translate([W - PCB_X - 1.7, rail_y0, FLOOR - e]) cube([PCB_X + 1.7 - WALL + e, SLOT_W + 2.1, H - FLOOR + e]);
    // Schiebeschalter: Leisten oben und unten an der Rückwand, Distanzrahmen an der Seitenwand
    for (dz = [-1, 1])
        translate([SW_X0 + 1, SW_C[0] - SW_BODY[1]/2 + 0.6, SW_C[1] + dz*(SW_BODY[2]/2 + 0.15) + (dz < 0 ? -1.2 : 0)])
            cube([W - WALL - (SW_X0 + 1) + e, D - WALL - (SW_C[0] - SW_BODY[1]/2 + 0.6) + e, 1.2]);
    translate([SW_X1 + 0.1, SW_C[0] - SW_BODY[1]/2, SW_C[1] - SW_BODY[2]/2]) difference() {
        cube([SW_GAP - 0.1 + e, SW_BODY[1], SW_BODY[2]]);
        translate([-1, SW_BODY[1]/2 - SW_KNOB[1]/2 - 0.3, SW_BODY[2]/2 - (SW_KNOB[2] + SW_TRAVEL)/2 - 0.3])
            cube([SW_GAP + 2, SW_KNOB[1] + 0.6, SW_KNOB[2] + SW_TRAVEL + 0.6]);
    }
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
        // ARRI-Passstiftlöcher, unten leicht angefast
        if (ARRI_PINS) for (sx = [-1, 1]) translate([TRIPOD_C[0] + sx*ARRI_PCD/2, TRIPOD_C[1], -e]) {
            cylinder(d = ARRI_PIN_D, h = ARRI_PIN_L, $fn = 32);
            cylinder(d1 = ARRI_PIN_D + 0.8, d2 = ARRI_PIN_D, h = 0.4, $fn = 32);
        }
        // USB-C links (XIAO) und rechts (Laden), hochkant
        translate([-e, XIAO_USB_Y, XIAO_CZ]) rrect_x(USB_HOLE[1], USB_HOLE[0], 1.4, WALL + 0.5);
        translate([W - WALL - 1, CHG_USB_Y, CHG_USB_Z]) rrect_x(USB_HOLE[1], USB_HOLE[0], 1.4, WALL + 2);
        // Beschriftung: Blitz an der Ladebuchse, "</>" an der XIAO-Buchse
        if (LABEL_CHG)  engrave_side(true,  CHG_USB_Y - LABEL_GAP, CHG_USB_Z) sym_bolt();
        if (LABEL_DATA) engrave_side(false, XIAO_USB_Y - LABEL_GAP, XIAO_CZ) sym_code();
        // Schiebeschalter: Platz in der Innenleiste, Schlitz für den Knopf
        translate([SW_X0 - 0.2, SW_C[0] - SW_BODY[1]/2 - 0.15, SW_C[1] - SW_BODY[2]/2 - 0.15])
            cube([SW_BODY[0] + 0.3, SW_BODY[1] + 0.3, SW_BODY[2] + 0.3]);
        translate([W - WALL - 1, SW_C[0], SW_C[1]]) rrect_x(SW_KNOB[1] + 0.6, SW_KNOB[2] + SW_TRAVEL + 0.6, 0.6, WALL + 2);
        // Taster-Öffnung in der Rückwand, außen leicht angefast
        translate([BTN_C[0], D - WALL - 1, BTN_C[1]]) rotate([-90, 0, 0]) cylinder(d = BTN_HOLE, h = WALL + 2, $fn = 48);
        translate([BTN_C[0], D - 0.6, BTN_C[1]]) rotate([-90, 0, 0]) cylinder(d1 = BTN_HOLE, d2 = BTN_HOLE + 1.4, h = 0.6 + e, $fn = 48);
        // OLED-Fenster
        translate([OLED_WIN_C[0], D - WALL - 1, OLED_WIN_C[1]]) rrect_y(OLED_WIN[0], OLED_WIN[1], 1, WALL + 2);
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
            if (CLOSURE == "snap") for (p = SNAPS) snap_hook(p);
        }
        // Aussparung für den Diffusor (oben schmal, darunter Flansch)
        translate([(W - WIN_W)/2 - CL, -1, H + 1]) cube([WIN_W + 2*CL, DIF_TOP + 1 + CL, LID_T]);
        translate([(W - WIN_W)/2 - WING - CL, -1, H - e]) cube([WIN_W + 2*WING + 2*CL, DIF_TOP + 1.5, 1 + 2*e]);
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

// ---------- Tasterknopf (Rückwand; Kragen innen hält ihn, der Taster drückt ihn nach außen) ----------
module knob() {
    cylinder(d = KNOB_BASE[0], h = KNOB_BASE[1], $fn = 48);
    cylinder(d = 6.0, h = KNOB_L, $fn = 48);
}
module knob_in_place() translate([BTN_C[0], KNOB_Y0, BTN_C[1]]) rotate([-90, 0, 0]) knob();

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
    if (sel < 0 || sel == 8) color("#eeeeee") translate([LED_BACK[0] - 2.5, D - WALL - 1.6 - 0.2, LED_BACK[1] - 2.5]) cube([5, 1.6, 5]);
    if (sel < 0 || sel == 9) color("#e0262f") translate([(W - STRIP[0])/2, PART_Y - STRIP[1], STRIP_Z]) cube(STRIP);
    if (sel < 0 || sel == 10) color("#222") translate([BTN_C[0] - 3, PCB_Y + PCB[1], BTN_C[1] - 3]) cube([6, BTN_H, 6]);
    if (sel < 0 || sel == 11) color("#c8a24a") translate([TRIPOD_C[0], TRIPOD_C[1], 0.3]) cylinder(d = 8.7, h = 6.4);
    if (sel < 0 || sel == 12) translate([0, 0, lid_dz]) color("#d9a441") translate([ANT_X, ANT_Y, H - ANT[1] - 0.05]) cube([ANT[0], ANT[2], ANT[1]]);
    if (sel < 0 || sel == 13) color("#222") knob_in_place();
    if (sel < 0 || sel == 14) color("#c8ccd2") translate([SW_X0, SW_C[0] - SW_BODY[1]/2, SW_C[1] - SW_BODY[2]/2]) cube(SW_BODY);
    if (sel < 0 || sel == 15) color("#222") translate([SW_X1, SW_C[0] - SW_KNOB[1]/2, SW_C[1] - SW_KNOB[2]/2 + SW_TRAVEL/2]) cube(SW_KNOB);
    if (sel < 0 || sel == 16) color("#b0b0b0") translate([SW_X0 - SW_PINS, SW_C[0] - 0.4, SW_C[1] - 5]) cube([SW_PINS, 0.8, 10]);
}
N_MODULES = 17;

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
// Längsschnitt (Ansicht von links)
SECTION_X = BTN_C[0];
module cutter() translate([-1, -10, -10]) cube([SECTION_X + 1, D + 20, H + 20]);
if (PART == "section") {
    color("#3b3f45") intersection() { body(); cutter(); }
    color("#4a4f57") intersection() { lid(); cutter(); }
    color("#f3dede") intersection() { diffusor(); cutter(); }
    for (i = [0 : N_MODULES - 1]) intersection() { modules(i); cutter(); }
}
MOD = 0;
if (PART == "mod") modules(MOD);
