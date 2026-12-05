// Tally-Station: Bodenwanne, Haube, Frontblende, Rackohren
// Maße in mm. X = links -> rechts (von vorne), Y = vorne -> hinten, Z = unten -> oben.
//
// Export: openscad -D 'PART="tray"' -o tray.stl station.scad
// PART: "tray" | "hood" | "front" | "ear10" | "ear19" | "ear19x2" | "joiner19x2"
//       "assembly" | "modules" | "check"
// Alle Maße mit "MESSEN" am echten Teil prüfen, dann hier ändern.

PART = "assembly";
EXPLODE = 0;
$fn = 40;
e = 0.01;

// ---------- Gehäuse ----------
W = 170; D = 130; H = 40;
WALL = 2.5;
TRAY_H = 14;                 // Trennfuge Wanne / Haube
R = 3;
CHAMF = 0.6;
LIP = 1.5;                   // Rahmen vor der Blende (unten, oben, seitlich)

// ---------- Frontblende ----------
FP_Y = LIP;                  // Vorderseite der Blende
FP_T = 3;
FP_GROOVE = 1.0;             // Nut in den Seitenwänden
FP_X0 = WALL - FP_GROOVE + 0.2;
FP_X1 = W - FP_X0;
FP_Z0 = WALL + 0.1; FP_Z1 = H - WALL - 0.1;

DISP_C = [64, 20];           // Display-Mitte (X, Z)
BEZEL = [66, 34, 0.8];       // erhabener Rahmen, 0,8 vor der Blende
WIN = [44.5, 24.5];          // Sichtfenster
DISP_MOD = [51.2, 27.3];     // Modul 1,9" ST7789 (z. B. Waveshare)  MESSEN
DISP_T = 3.4;                // Glas + Platine  MESSEN
DISP_ACTIVE_DX = 0;          // Versatz Sichtfläche gegen Modulmitte  MESSEN
DISP_ACTIVE_DZ = 0;

ENC_C = [118, 20];           // Drehgeber EC11
ENC_HOLE = 7.5;              // Gewindehals M7
ENC_BODY = [12, 6.5, 12];    // Körper (B x Höhe über Platine x H)  MESSEN
ENC_BUSH = 7;                // Länge Gewindehals  MESSEN
ENC_RECESS = [22, 1.0];      // Mulde um den Knopf vorne (Ø, Tiefe)
ENC_THREAD_OUT = 2.5;        // so weit soll der Hals vorne herausstehen (Mutter 2 mm)

PWR_C = [154, 20];           // Ringtaster 12 mm
PWR_HOLE = 12.2;
PWR_BODY = [14, 25];         // Ø x Tiefe hinter der Blende  MESSEN

// ---------- Bedienplatine (Lochraster 24 x 12) ----------
PB = [61, 1.6, 30.5];
PB_X = 83.46;
PB_Z = 4.5;
// Platine so weit vorne, dass der Gewindehals durch die Blende reicht
PB_Y = FP_Y + ENC_RECESS[1] - ENC_THREAD_OUT + ENC_BUSH + ENC_BODY[1];   // = 13
J1_C = [100, 29.9];          // Mitte Wannenstecker J1 (X, Z), siehe docs/img/station-lochraster.svg
POST = [5, 6.6];
SLOT = [2.0, 1.3];           // Nutbreite (Platine 1,6), Eingriff
// Nutsäulen: X-Bereich links / rechts (rechts schmal wegen Ringtaster)
POST_X = [[PB_X - SLOT[1] - 1.6, PB_X + 2], [PB_X + PB[0] - 2, PB_X + PB[0] + SLOT[1] + 1.0]];

// ---------- Olimex ESP32-POE-ISO ----------
OLI = [28, 98, 1.6];
OLI_X = 100;
OLI_Y = D - WALL - OLI[1] - 0.1;     // RJ45 bündig an der Rückwand
OLI_Z = 6.5;                 // Unterseite Platine über 0
OLI_H = 20;                  // Bauhöhe inkl. RJ45
// Befestigungslöcher relativ zur Platinenecke vorne links  MESSEN (ab Rev. K vorhanden)
OLI_HOLES = [[3, 3], [25, 3], [3, 80], [25, 80]];
RJ45 = [16.4, 14.2];         // Ausschnitt B x H
RJ45_DZ = 1.6;               // Unterkante über Platinenunterseite

USBC_C = [88, 19.7];         // USB-C-Einbaubuchse hinten (X, Z)
USBC_CUT = [9.8, 3.8];
USBC_SCREW_DX = 0;           // Schraubenabstand/2 der Buchse, 0 = keine  MESSEN
SMA_C = [144, 31];
SMA_D = 6.5; SMA_FLAT = 5.9; // 1/4"-36, mit Abflachung gegen Verdrehen

// ---------- Schrauben ----------
INS_D = 4.0; INS_L = 5.0;    // Einschmelzmutter M3 (Ø4,6 x 4 bis 5,7)  Loch Ø4,0
M3_D = 3.4;
M3_HEAD = 6.4;               // Senkkopf DIN 7991 / Linsenkopf
LID_POSTS = [[6.2, 34], [W - 6.2, 34], [6.2, D - 8.2], [W - 6.2, D - 8.2]];
POST_R = 4;
FRONT_SCREWS = [25, 145];    // X; von unten in die Blende
FRONT_SCREW_Y = FP_Y + FP_T + 3;
EAR_BOSS_Y = [15, 50];       // Rackohr-Schrauben, Höhe EAR_BOSS_Z
EAR_BOSS_Z = 7.5;
JOIN_BOSS = [[12, D - 15], [W - 12, D - 15]];   // für den 19"-Doppelverbinder
FEET = [[20, 20], [W - 20, 20], [20, D - 20], [W - 20, D - 20]];
FOOT_D = 12.6;

VENTS = [for (i = [0:5]) 96 + i*6];   // Lüftungsschlitze über dem PoE-Teil
VENT_Y = [63, 95];

// ---------- Hilfen ----------
module rbox(s, r = R, ch = 0) {
    hull() for (x = [r, s[0]-r], y = [r, s[1]-r]) translate([x, y, 0]) {
        if (ch > 0) { cylinder(r1 = r - ch, r2 = r, h = ch); translate([0, 0, ch]) cylinder(r = r, h = s[2] - ch); }
        else cylinder(r = r, h = s[2]);
    }
}
module shell() {
    difference() {
        rbox([W, D, H], R, CHAMF);
        translate([WALL, -1, WALL]) cube([W - 2*WALL, D - WALL + 1, H - 2*WALL]);
        // Seitliche Nuten für die Blende
        translate([WALL - FP_GROOVE, FP_Y - 0.2, WALL]) cube([W - 2*WALL + 2*FP_GROOVE, FP_T + 0.4, H - 2*WALL]);
        // Rahmen vorne: nur LIP stehen lassen
        translate([WALL, -1, WALL + LIP]) cube([W - 2*WALL, FP_Y + 1 + e, H - 2*WALL - 2*LIP]);
    }
    // Rahmen unten/oben vor der Blende
    translate([WALL - e, 0, WALL - e]) cube([W - 2*WALL + 2*e, LIP, LIP + e]);
    translate([WALL - e, 0, H - WALL - LIP]) cube([W - 2*WALL + 2*e, LIP, LIP + e]);
}
module d_hole(d, flat, t) {
    intersection() { cylinder(d = d, h = t); translate([-flat/2, -d, 0]) cube([flat, 2*d, t]); }
}

// ---------- gemeinsamer Körper, später an der Fuge geteilt ----------
module box_solid() {
    shell();
    // Nutsäulen der Bedienplatine (Wanne, ragen in die Haube)
    for (q = POST_X) translate([q[0], PB_Y - 2.5, WALL - e]) cube([q[1] - q[0], POST[1], 31.5]);
    // Dome der Olimex
    for (h = OLI_HOLES) translate([OLI_X + h[0], OLI_Y + h[1], WALL - e]) cylinder(d = 7.5, h = OLI_Z - WALL + e);
    // Deckelsäulen (Wanne: Durchgang, Haube: Einschmelzmutter)
    for (c = LID_POSTS) translate([c[0], c[1], WALL - e]) cylinder(r = POST_R, h = H - 2*WALL + 2*e);
    // Bossen für die Rackohren (Mutter von außen)
    for (s = [0, 1], y = EAR_BOSS_Y)
        translate([s ? W - WALL - 6 + e : WALL - e, y, EAR_BOSS_Z]) rotate([0, 90, 0]) cylinder(d = 9, h = 6);
    // Bossen für den 19"-Doppelverbinder (Mutter von unten)
    for (c = JOIN_BOSS) translate([c[0], c[1], WALL - e]) cylinder(d = 9, h = INS_L + 1.5);
    // Rippe im Deckel: hält die Bedienplatine
    translate([PB_X + 3, PB_Y + 0.1, PB_Z + PB[2] + 0.3]) cube([PB[0] - 6, PB[1] - 0.2, H - WALL - PB_Z - PB[2] - 0.3 + e]);
}

module box_cuts() {
    // Nuten in den Säulen
    translate([PB_X - SLOT[1], PB_Y - (SLOT[0] - PB[1])/2, PB_Z]) cube([SLOT[1] + 3, SLOT[0], WALL + 31.5 - PB_Z + e]);
    translate([PB_X + PB[0] - 3, PB_Y - (SLOT[0] - PB[1])/2, PB_Z]) cube([SLOT[1] + 3, SLOT[0], WALL + 31.5 - PB_Z + e]);
    // Olimex-Gewinde
    for (h = OLI_HOLES) translate([OLI_X + h[0], OLI_Y + h[1], WALL]) cylinder(d = INS_D, h = OLI_Z);
    // Deckelschrauben: Wanne Durchgang + tiefe Kopfsenkung von unten, Haube Mutter
    for (c = LID_POSTS) translate([c[0], c[1], -e]) {
        cylinder(d = M3_D, h = TRAY_H + 1);
        cylinder(d = M3_HEAD + 0.4, h = TRAY_H - 3);
        translate([0, 0, TRAY_H - e]) cylinder(d = INS_D, h = INS_L + 1);
    }
    // Rackohr-Muttern von außen
    for (s = [0, 1], y = EAR_BOSS_Y)
        translate([s ? W - INS_L - 1 : -e, y, EAR_BOSS_Z]) rotate([0, 90, 0]) cylinder(d = INS_D, h = INS_L + 1 + e);
    for (c = JOIN_BOSS) translate([c[0], c[1], -e]) cylinder(d = INS_D, h = INS_L + 1);
    // Blende: Senkschrauben von unten
    for (x = FRONT_SCREWS) translate([x, FRONT_SCREW_Y, -e]) {
        cylinder(d = M3_D, h = WALL + 1);
        cylinder(d1 = M3_HEAD, d2 = M3_D, h = (M3_HEAD - M3_D)/2);
    }
    // Füße: flache Mulden
    for (f = FEET) translate([f[0], f[1], -e]) cylinder(d = FOOT_D, h = 0.6);
    // Rückwand: RJ45, USB-C, SMA
    translate([OLI_X + OLI[0]/2 - RJ45[0]/2, D - WALL - 1, OLI_Z + RJ45_DZ]) cube([RJ45[0], WALL + 2, RJ45[1]]);
    translate([USBC_C[0], D - WALL - 1, USBC_C[1]]) rotate([-90, 0, 0]) linear_extrude(WALL + 2)
        offset(1.5) square([USBC_CUT[0] - 3, USBC_CUT[1] - 3], center = true);
    if (USBC_SCREW_DX > 0) for (s = [-1, 1])
        translate([USBC_C[0] + s*USBC_SCREW_DX, D - WALL - 1, USBC_C[1]]) rotate([-90, 0, 0]) cylinder(d = 3.2, h = WALL + 2);
    translate([SMA_C[0], D - WALL - 1, SMA_C[1]]) rotate([-90, 0, 0]) d_hole(SMA_D, SMA_FLAT, WALL + 2);
    // Lüftung
    for (x = VENTS) translate([x - 1, VENT_Y[0], H - WALL - 1]) hull() {
        translate([1, 1, 0]) cylinder(d = 2, h = WALL + 2);
        translate([1, VENT_Y[1] - VENT_Y[0] - 1, 0]) cylinder(d = 2, h = WALL + 2);
    }
}

module box() difference() { box_solid(); box_cuts(); }

// Zentrierrand: Haube greift über einen Steg der Wanne
// Sockel des Zentrierrands an der Wand, unten 45° angeschrägt
module lip_wedge(len) {   // entlang +Y, Wand bei x = 0, Steg nach +x
    rotate([90, 0, 0]) mirror([0, 0, 1]) linear_extrude(len)
        polygon([[-e, TRAY_H - 3], [1.4, TRAY_H - 1.6], [1.4, TRAY_H + e], [-e, TRAY_H + e]]);
}
module lip_base() {
    translate([WALL, 10, 0]) lip_wedge(D - WALL - 10);
    translate([W - WALL, 10, 0]) mirror([1, 0, 0]) lip_wedge(D - WALL - 10);
    translate([W - WALL, D - WALL, 0]) rotate([0, 0, 90]) lip_wedge(W - 2*WALL);
}
module tray_lip(g = 0, base = false) {
    difference() {
        union() {
            translate([WALL + 0.2 - g, 10 - g, TRAY_H - e]) cube([W - 2*WALL - 0.4 + 2*g, D - WALL - 10.2 + 2*g, 2 + g]);
            if (base) lip_base();
        }
        translate([WALL + 1.4 + g, 9, TRAY_H - 4]) cube([W - 2*WALL - 2.8 - 2*g, D - WALL - 10.6 - g, 7 + g]);
        for (c = LID_POSTS) translate([c[0], c[1], 0]) cylinder(r = POST_R + 0.4 - g, h = 40);
        for (q = POST_X) translate([q[0] - 0.5 + g, 0, 0]) cube([q[1] - q[0] + 1 - 2*g, 40, 40]);
        translate([OLI_X + OLI[0]/2 - RJ45[0]/2 - 1 + g, D - 20, 0]) cube([RJ45[0] + 2 - 2*g, 30, 40]);   // RJ45
    }
}

module tray() {
    intersection() { box(); translate([-1, -1, -1]) cube([W + 2, D + 2, TRAY_H + 1]); }
    // Nutsäulen ragen über die Fuge
    difference() {
        intersection() { box(); for (q = POST_X) translate([q[0] - e, PB_Y - 2.5 - e, TRAY_H - e]) cube([q[1] - q[0] + 2*e, POST[1] + 2*e, WALL + 31.5 - TRAY_H + 2*e]); }
    }
    tray_lip(base = true);
}
module hood() {
    difference() {
        intersection() { box(); translate([-1, -1, TRAY_H]) cube([W + 2, D + 2, H]); }
        // Platz für die Nutsäulen und den Zentrierrand
        for (q = POST_X) translate([q[0] - 0.3, PB_Y - 2.8, TRAY_H - 1]) cube([q[1] - q[0] + 0.6, POST[1] + 0.6, 31.5 + WALL - TRAY_H + 1.3]);
        tray_lip(0.25);
    }
}

// ---------- Frontblende (Sichtseite nach unten drucken) ----------
module front() {
    difference() {
        union() {
            translate([FP_X0, FP_Y, FP_Z0]) cube([FP_X1 - FP_X0, FP_T, FP_Z1 - FP_Z0]);
            // erhabener Displayrahmen
            translate([DISP_C[0], FP_Y + e, DISP_C[1]]) rotate([90, 0, 0]) linear_extrude(BEZEL[2] + e)
                offset(4) square([BEZEL[0] - 8, BEZEL[1] - 8], center = true);
            // Display: zwei Führungen mit Anschlag hinten, Auflage unten
            dm0 = DISP_C[0] - DISP_MOD[0]/2 - DISP_ACTIVE_DX;
            dz0 = DISP_C[1] - DISP_MOD[1]/2 - DISP_ACTIVE_DZ;
            for (k = [0, 1]) {
                xo = k == 0 ? dm0 - 1.8 - 0.2 : dm0 + DISP_MOD[0] + 0.2;
                xi = k == 0 ? dm0 - 1.8 - 0.2 : dm0 + DISP_MOD[0] - 1.2;
                translate([xo, FP_Y + FP_T - e, dz0 - 1]) cube([1.8, DISP_T + 0.3 + 1.6, FP_Z1 - dz0 + 1 - 0.5]);
                translate([xi, FP_Y + FP_T + DISP_T + 0.3, dz0 - 1]) cube([3.0, 1.6, FP_Z1 - dz0 + 1 - 0.5]);
                translate([xi, FP_Y + FP_T - e, dz0 - 1.2]) cube([3.0, DISP_T + 0.3 + e, 1.2]);
            }
            // Bossen für die Schrauben von unten
            for (x = FRONT_SCREWS) translate([x - 4.5, FP_Y + FP_T - e, FP_Z0]) cube([9, 6, INS_L + 2.5]);
        }
        translate([DISP_C[0], FP_Y + FP_T + 1, DISP_C[1]]) rotate([90, 0, 0]) linear_extrude(FP_T + BEZEL[2] + 2)
            offset(1.5) square([WIN[0] - 3, WIN[1] - 3], center = true);
        // Drehgeber: Loch + Mulde für den Knopf
        translate([ENC_C[0], FP_Y + FP_T + 1, ENC_C[1]]) rotate([90, 0, 0]) cylinder(d = ENC_HOLE, h = FP_T + 2);
        translate([ENC_C[0], FP_Y + ENC_RECESS[1], ENC_C[1]]) rotate([90, 0, 0]) cylinder(d = ENC_RECESS[0], h = ENC_RECESS[1] + 1, $fn = 96);
        // Ringtaster
        translate([PWR_C[0], FP_Y + FP_T + 1, PWR_C[1]]) rotate([90, 0, 0]) cylinder(d = PWR_HOLE, h = FP_T + 2, $fn = 64);
        for (x = FRONT_SCREWS) translate([x, FRONT_SCREW_Y, FP_Z0 - e]) cylinder(d = INS_D, h = INS_L + 0.5);
    }
}

// ---------- Rackohren ----------
U = 44.45;
EAR_T = 3;
EAR_LASCHE = 60;
EAR_PLATE_H = U - 0.8;
EAR_Z0 = (H - EAR_PLATE_H)/2;          // Box mittig in 1 HE
RACK_HOLE_Z = [6.35, 38.1];             // ab Unterkante HE
SLOT_L = 10; SLOT_H = 6.4;

// rechtes Ohr (links = gespiegelt); width = Ohrbreite ab Box, hole = Lochmitte ab Box
module ear(width, hole, rib = false) {
    difference() {
        union() {
            translate([W, 0, EAR_Z0]) cube([width, EAR_T, EAR_PLATE_H]);           // Frontplatte
            translate([W, 0, 0]) cube([EAR_T, EAR_LASCHE, H]);                      // Lasche
            translate([W, 0, 0]) hull() {                                           // Kehle
                cube([EAR_T, EAR_T + 6, H]);
                cube([EAR_T + 6, EAR_T, H]);
            }
            if (rib) {
                translate([W, 0, EAR_Z0]) cube([width - 3, 15, EAR_T]);             // Versteifung unten
                translate([W, 0, EAR_Z0 + EAR_PLATE_H - EAR_T]) cube([width - 3, 15, EAR_T]);
            }
        }
        for (z = RACK_HOLE_Z) translate([W + hole, -1, EAR_Z0 - 0.4 + z]) hull()
            for (dx = [-(SLOT_L - SLOT_H)/2, (SLOT_L - SLOT_H)/2]) translate([dx, 0, 0]) rotate([-90, 0, 0]) cylinder(d = SLOT_H, h = 30);
        for (y = EAR_BOSS_Y) translate([W - 1, y, EAR_BOSS_Z]) rotate([0, 90, 0]) {
            cylinder(d = M3_D, h = EAR_T + 2);
            translate([0, 0, 1 + EAR_T - 1.5]) cylinder(d = 6.2, h = 10);
        }
    }
}
module ear_pair(width, hole, rib = false) {
    ear(width, hole, rib);
    translate([W/2, 0, 0]) mirror([1, 0, 0]) translate([-W/2, 0, 0]) ear(width, hole, rib);
}
// Verbinder für zwei Stationen im 19"-Rack (2 mm Fuge), unten hinten
module joiner() {
    gap = 2;
    span = (W - JOIN_BOSS[1][0]) + gap + JOIN_BOSS[0][0];
    difference() {
        translate([-span/2 - 8, -10, 0]) cube([span + 16, 20, 3]);
        for (s = [-1, 1]) translate([s*span/2, 0, -e]) {
            cylinder(d = M3_D, h = 4);
            translate([0, 0, 3 - (M3_HEAD - M3_D)/2]) cylinder(d1 = M3_D, d2 = M3_HEAD, h = (M3_HEAD - M3_D)/2 + e);
        }
    }
}

// ---------- Platzhalter der Module ----------
module modules(sel = -1) {
    dm0 = DISP_C[0] - DISP_MOD[0]/2 - DISP_ACTIVE_DX;
    if (sel < 0 || sel == 0) color("#111") translate([dm0, FP_Y + FP_T + 0.05, DISP_C[1] - DISP_MOD[1]/2 - DISP_ACTIVE_DZ]) cube([DISP_MOD[0], DISP_T, DISP_MOD[1]]);
    if (sel < 0 || sel == 1) color("#c8a96a") translate([PB_X, PB_Y, PB_Z]) cube(PB);
    if (sel < 0 || sel == 2) color("#555") translate([ENC_C[0] - ENC_BODY[0]/2, PB_Y - ENC_BODY[1], ENC_C[1] - ENC_BODY[2]/2]) cube(ENC_BODY);
    if (sel < 0 || sel == 3) color("#999") translate([ENC_C[0], PB_Y - ENC_BODY[1], ENC_C[1]]) rotate([90, 0, 0]) cylinder(d = 7, h = ENC_BUSH);
    if (sel < 0 || sel == 4) color("#333") translate([ENC_C[0], FP_Y + ENC_RECESS[1] - 0.3, ENC_C[1]]) rotate([90, 0, 0]) cylinder(d = 17, h = 15);
    if (sel < 0 || sel == 5) color("#aaa") translate([PWR_C[0], FP_Y + FP_T + 0.05, PWR_C[1]]) rotate([-90, 0, 0]) cylinder(d = PWR_BODY[0], h = PWR_BODY[1]);
    if (sel < 0 || sel == 6) color("#1d6b3a") translate([OLI_X, OLI_Y, OLI_Z]) cube(OLI);
    if (sel < 0 || sel == 7) color("#bbb") translate([OLI_X + OLI[0]/2 - 8, D - WALL - 21.5, OLI_Z + OLI[2]]) cube([16, 21.4, 13.3]);
    if (sel < 0 || sel == 8) color("#3a3") translate([OLI_X + 2, OLI_Y + 30, OLI_Z + OLI[2]]) cube([24, 30, OLI_H - 13.3 - OLI[2] + 5]);
    if (sel < 0 || sel == 9) color("#d4af37") translate([SMA_C[0], D - WALL - 8, SMA_C[1]]) rotate([-90, 0, 0]) cylinder(d = 8, h = 7.9);
    if (sel < 0 || sel == 10) color("#888") translate([USBC_C[0] - 6, D - WALL - 18, USBC_C[1] - 3.5]) cube([12, 17.9, 7]);
    if (sel < 0 || sel == 11) color("#888") translate([14, 30, WALL]) cube([66, 76, 0.1]);  // Reservefläche
    // J1: Wannenstecker 2x5 gerade (20,3 x 8,9 x 9,0) hinten auf der Bedienplatine, darauf die IDC-Buchse
    if (sel < 0 || sel == 12) color("#222") translate([J1_C[0] - 10.15, PB_Y + PB[1], J1_C[1] - 4.45]) cube([20.3, 9.0, 8.9]);
    if (sel < 0 || sel == 13) color("#777") translate([J1_C[0] - 7.6, PB_Y + PB[1] + 9.0, J1_C[1] - 3.5]) cube([15.2, 9.5, 7.0]);
}
N_MODULES = 14;

// ---------- Ausgabe ----------
if (PART == "tray") tray();
if (PART == "hood") translate([0, D, H]) rotate([180, 0, 0]) hood();
if (PART == "front") translate([0, 0, -FP_Z0]) front();   // stehend drucken
if (PART == "front_in_place") front();
if (PART == "hood_in_place") hood();
if (PART == "ear10") rotate([90, 0, 0]) translate([-W, 0, 0]) ear(42, 33.3);
if (PART == "ear19") rotate([90, 0, 0]) translate([-W, 0, 0]) ear(156, 147.6, true);
if (PART == "ear19x2") rotate([90, 0, 0]) translate([-W, 0, 0]) ear(70, 61.6);
if (PART == "ear10l") mirror([1, 0, 0]) rotate([90, 0, 0]) translate([-W, 0, 0]) ear(42, 33.3);
if (PART == "ear19l") mirror([1, 0, 0]) rotate([90, 0, 0]) translate([-W, 0, 0]) ear(156, 147.6, true);
if (PART == "ear19x2l") mirror([1, 0, 0]) rotate([90, 0, 0]) translate([-W, 0, 0]) ear(70, 61.6);
if (PART == "joiner19x2") joiner();
if (PART == "modules") modules();
if (PART == "assembly") {
    color("#2b2e33") tray();
    color("#33373d", 0.92) translate([0, 0, EXPLODE]) hood();
    color("#1d2024") translate([0, -EXPLODE, 0]) front();
    modules();
}
if (PART == "rack10") { color("#2b2e33") { tray(); hood(); front(); } color("#555") ear_pair(42, 33.3); }
CHK = 0;
if (PART == "check") intersection() { union() { tray(); hood(); front(); } modules(CHK); }

// Ansicht ohne Haube
if (PART == "open") {
    color("#2b2e33") tray();
    color("#1d2024") front();
    modules();
}
MOD = 0;
if (PART == "mod") modules(MOD);
