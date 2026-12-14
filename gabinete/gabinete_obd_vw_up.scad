// ============================================================================
// GABINETE COMPUTADORA DE ABORDO OBD-II - VW TAKE UP! 2019
// Hardware: ESP32-WROOM-32 (38 pines USB-C) + LCD ST7789 1.9" + Pulsador 10mm
// Material recomendado: PETG, ABS o ASA (NO usar PLA por el calor del tablero)
// ============================================================================

// --- MODO DE VISUALIZACIÓN / EXPORTACIÓN ---
// Cambia este valor antes de renderizar (F6) y exportar a STL:
// "imprimir"   -> Cuerpo y tapa apoyados en Z=0 listos para exportar STL
// "ensamblado" -> Vista previa armada (con tapa ligeramente separada)
// "cuerpo"     -> Solo el cuerpo principal
// "tapa"       -> Solo la tapa trasera a presión
modo = "imprimir";

// --- PARÁMETROS GENERALES (en milímetros) ---
pared       = 2.4;   // Espesor de paredes (múltiplo de boquilla 0.4mm -> 6 perímetros)
tol         = 0.35;  // Holgura de impresión para encastres y placas
radio_ext   = 2.5;   // Redondeo exterior de esquinas
$fn         = 40;    // Suavidad de curvas y cilindros

// --- DIMENSIONES DE COMPONENTES ---
// 1. Pantalla ST7789 1.9" (apaisada)
pcb_lcd_w   = 62.0;  // 6.2 cm
pcb_lcd_h   = 29.0;  // 2.9 cm
pcb_lcd_t   = 2.0;   // Espesor PCB + margen frontal
vidrio_w    = 50.0;  // 5.0 cm (área visible)
vidrio_h    = 25.0;  // 2.5 cm (área visible, centrada)

// 2. ESP32-WROOM-32 (5.0 x 2.6 x 2.0 cm)
esp_l       = 50.0;  // Largo (orientado en X, hacia la pared derecha)
esp_w       = 26.0;  // Ancho (orientado en Y, contra el fondo)
esp_h       = 20.0;  // Alto con pines

// 3. Botón único (en pared derecha, contra el frente)
boton_diam  = 10.2;  // 1.0 cm + 0.2mm de holgura para que entre sin limar

// 4. Salida USB-C (en pared derecha, casi contra el fondo)
usbc_w      = 13.5;  // Ancho del conector/ficha USB-C (en Y)
usbc_h      = 8.5;   // Alto del conector/ficha USB-C (en Z)
usbc_z_piso = 6.5;   // Altura del centro del USB-C desde el piso interior

// --- DIMENSIONES INTERNAS DEL GABINETE ---
// Cara interior de la tapa superior: 66mm x 62mm (cumple >= 6cm)
int_x       = pcb_lcd_w + 4.0;   // 66.0 mm de ancho interior
int_y       = 62.0;              // 62.0 mm de profundidad interior (>= 6 cm)
int_z       = pcb_lcd_h + 3.0;   // 32.0 mm de alto interior (entra LCD 29mm y ESP 20mm)

// Dimensiones externas resultantes
ext_x       = int_x + 2 * pared; // 70.8 mm
ext_y       = int_y + 2 * pared; // 66.8 mm (incluyendo tapa trasera)
ext_z       = int_z + 2 * pared; // 36.8 mm

// --- VISERA ANTI-REFLEJO ---
visera_largo = 18.0; // Cuánto sobresale hacia adelante (Y negativo)
visera_bajada = 20.0; // Cuánto baja por los costados en diagonal

// --- CIERRE A PRESIÓN (SNAP-FIT) ---
labio_prof   = 6.0;  // Profundidad del labio interno de la tapa trasera
traba_ancho  = 12.0; // Ancho de cada traba a presión
traba_radio  = 0.65; // Relieve del diente de presión (0.6-0.7mm ideal en PETG/ABS)


// ============================================================================
// MÓDULOS AUXILIARES
// ============================================================================

// Caja con esquinas redondeadas en X-Z (perfil frontal suave)
module caja_redondeada_xz(x, y, z, r) {
    hull() {
        for (px = [r, x - r], pz = [r, z - r]) {
            translate([px, 0, pz])
                rotate([-90, 0, 0])
                    cylinder(h = y, r = r);
        }
    }
}

// Ranura tipo estadio (para conector USB-C) orientada en plano Y-Z
module ranura_usbc(w, h, prof) {
    r = h / 2;
    hull() {
        translate([0, -(w/2 - r), 0]) rotate([0, 90, 0]) cylinder(h = prof, r = r);
        translate([0,  (w/2 - r), 0]) rotate([0, 90, 0]) cylinder(h = prof, r = r);
    }
}

// ============================================================================
// CUERPO PRINCIPAL DEL GABINETE
// Sistema de ejes:
//   X: 0 (izquierda) -> ext_x (derecha, mirando la pantalla de frente)
//   Y: 0 (frente/pantalla) -> ext_y - pared (fondo abierto donde encastra la tapa)
//   Z: 0 (base/tablero) -> ext_z (techo)
// ============================================================================
module cuerpo_principal() {
    largo_cuerpo = ext_y - pared; // La tapa trasera completa el último espesor 'pared'

    difference() {
        union() {
            // 1. Carcasa exterior principal
            caja_redondeada_xz(ext_x, largo_cuerpo, ext_z, radio_ext);

            // 2. Visera superior y laterales en diagonal (hacia -Y)
            visera();
        }

        // --- VACIADO INTERIOR ---
        // Abierto por detrás (Y = largo_cuerpo)
        translate([pared, pared, pared])
            cube([int_x, largo_cuerpo, int_z]);

        // --- VENTANA FRONTAL PARA EL VIDRIO DEL LCD (50 x 25 mm centrada) ---
        // Paso recto
        translate([ext_x/2 - (vidrio_w + 0.4)/2, -1, ext_z/2 - (vidrio_h + 0.4)/2])
            cube([vidrio_w + 0.4, pared + 2, vidrio_h + 0.4]);

        // Bisel frontal sutil (45°) para mejor ángulo de visión y estética
        hull() {
            translate([ext_x/2 - (vidrio_w + 0.4)/2, pared * 0.5, ext_z/2 - (vidrio_h + 0.4)/2])
                cube([vidrio_w + 0.4, 0.1, vidrio_h + 0.4]);
            translate([ext_x/2 - (vidrio_w + 2.4)/2, -0.1, ext_z/2 - (vidrio_h + 2.4)/2])
                cube([vidrio_w + 2.4, 0.1, vidrio_h + 2.4]);
        }

        // --- AGUJERO BOTÓN ÚNICO (10 mm) EN PARED DERECHA, CONTRA EL FRENTE ---
        // Ubicado en Y = pared + 14mm (despejado de la PCB del LCD y del ESP32)
        translate([ext_x - pared - 1, pared + 14.0, ext_z / 2])
            rotate([0, 90, 0])
                cylinder(h = pared + 2, d = boton_diam);

        // --- SALIDA CABLE USB-C EN PARED DERECHA, CASI CONTRA EL FONDO ---
        // Alineado con el centro del ESP32 (que ocupa los últimos 26mm del fondo)
        translate([ext_x - pared - 1, largo_cuerpo - 13.0, pared + usbc_z_piso])
            ranura_usbc(usbc_w, usbc_h, pared + 2);

        // --- MUESCAS INTERNAS PARA LAS TRABAS A PRESIÓN DE LA TAPA ---
        y_traba = largo_cuerpo - labio_prof + 2.0;
        for (px = [ext_x * 0.28, ext_x * 0.72]) {
            // Muesca en techo interior
            translate([px, y_traba, pared + int_z])
                rotate([0, 90, 0])
                    cylinder(h = traba_ancho + 1.0, r = traba_radio + 0.15, center = true);
            // Muesca en piso interior
            translate([px, y_traba, pared])
                rotate([0, 90, 0])
                    cylinder(h = traba_ancho + 1.0, r = traba_radio + 0.15, center = true);
        }

        // --- PEQUEÑA MUESCA INFERIOR PARA DESTRABAR LA TAPA CON LA UÑA ---
        translate([ext_x/2 - 6, largo_cuerpo - 1.5, -0.5])
            cube([12, 3.0, 2.0]);
    }

    // --- GUÍAS INTERNAS DE SUJECIÓN PARA LA PCB DEL LCD (62 x 29 mm) ---
    // Topes laterales que centran la placa contra la cara frontal
    guia_prof = pcb_lcd_t + 3.0;
    ancho_tope_x = (int_x - pcb_lcd_w - 2*tol) / 2;
    alto_tope_z  = (int_z - pcb_lcd_h - 2*tol) / 2;

    // Rieles izquierdo y derecho (dejan libre el centro para los pines traseros)
    translate([pared, pared, pared])
        cube([ancho_tope_x, guia_prof, int_z]);
    translate([ext_x - pared - ancho_tope_x, pared, pared])
        cube([ancho_tope_x, guia_prof, int_z]);

    // Topes inferior y superior (solo en extremos para no estorbar)
    for (px = [pared + ancho_tope_x, ext_x - pared - ancho_tope_x - 10]) {
        translate([px, pared, pared])
            cube([10, guia_prof, alto_tope_z]);
        translate([px, pared, pared + int_z - alto_tope_z])
            cube([10, guia_prof, alto_tope_z]);
    }

    // --- TOPE INTERNO PARA POSICIONAR EL ESP32 CONTRA EL FONDO Y LA DERECHA ---
    // Pequeña costilla en el piso a 27mm del fondo para que el ESP32 no se deslice hacia adelante
    translate([ext_x - pared - esp_l - 1, largo_cuerpo - esp_w - 2.0, pared])
        cube([esp_l, 1.8, 3.0]);
    // Costilla lateral izquierda del ESP32
    translate([ext_x - pared - esp_l - 2.2, largo_cuerpo - esp_w - 2.0, pared])
        cube([1.8, esp_w, 3.0]);
}

// ============================================================================
// VISERA ANTI-REFLEJO (Techo y aletas laterales en diagonal)
// ============================================================================
module visera() {
    // Techo de la visera
    hull() {
        translate([radio_ext, 0, ext_z - pared])
            cube([ext_x - 2*radio_ext, 1.0, pared]);
        translate([radio_ext, -visera_largo, ext_z - pared])
            cube([ext_x - 2*radio_ext, 1.0, pared]);
    }
    // Aleta lateral izquierda (en diagonal hacia abajo)
    hull() {
        translate([0, 0, ext_z - visera_bajada])
            cube([pared, 1.0, visera_bajada - radio_ext]);
        translate([0, -visera_largo, ext_z - pared - 2.0])
            cube([pared, 1.0, 2.0]);
        translate([radio_ext, -visera_largo, ext_z - pared])
            rotate([-90, 0, 0])
                cylinder(h = visera_largo + 1.0, r = radio_ext);
    }
    // Aleta lateral derecha (en diagonal hacia abajo)
    hull() {
        translate([ext_x - pared, 0, ext_z - visera_bajada])
            cube([pared, 1.0, visera_bajada - radio_ext]);
        translate([ext_x - pared, -visera_largo, ext_z - pared - 2.0])
            cube([pared, 1.0, 2.0]);
        translate([ext_x - radio_ext, -visera_largo, ext_z - pared])
            rotate([-90, 0, 0])
                cylinder(h = visera_largo + 1.0, r = radio_ext);
    }
}

// ============================================================================
// TAPA TRASERA CON CIERRE A PRESIÓN Y RANURAS DE VENTILACIÓN
// ============================================================================
module tapa_trasera() {
    labio_x = int_x - 2 * tol;
    labio_z = int_z - 2 * tol;
    esp_labio = 1.8;

    difference() {
        union() {
            // Placa trasera exterior (misma silueta redondeada que el cuerpo)
            caja_redondeada_xz(ext_x, pared, ext_z, radio_ext);

            // Labio interno que encastra dentro del cuerpo (hacia -Y)
            translate([pared + tol, -labio_prof, pared + tol])
                difference() {
                    cube([labio_x, labio_prof, labio_z]);
                    translate([esp_labio, -1, esp_labio])
                        cube([labio_x - 2*esp_labio, labio_prof + 2, labio_z - 2*esp_labio]);
                }

            // 4 Trabas a presión (2 arriba, 2 abajo)
            for (px = [ext_x * 0.28, ext_x * 0.72]) {
                // Traba superior
                translate([px, -labio_prof + 2.0, pared + tol + labio_z])
                    rotate([0, 90, 0])
                        cylinder(h = traba_ancho, r = traba_radio, center = true);
                // Traba inferior
                translate([px, -labio_prof + 2.0, pared + tol])
                    rotate([0, 90, 0])
                        cylinder(h = traba_ancho, r = traba_radio, center = true);
            }
        }

        // Ranuras de ventilación para disipar calor del ESP32 en verano
        for (i = [-2 : 2]) {
            translate([ext_x/2 + i * 9.0 - 1.2, -1, ext_z/2 - 8])
                cube([2.4, pared + 2, 16]);
        }
    }
}

// ============================================================================
// RENDERIZADO FINAL SEGÚN EL MODO ELEGIDO
// ============================================================================
if (modo == "ensamblado") {
    color("DimGray") cuerpo_principal();
    translate([0, ext_y + 12, 0])
        color("SteelBlue") tapa_trasera();
} else if (modo == "cuerpo") {
    cuerpo_principal();
} else if (modo == "tapa") {
    // Apoyada plana sobre la cama de impresión (Z = 0)
    rotate([-90, 0, 0])
        translate([0, -pared, 0])
            tapa_trasera();
} else if (modo == "imprimir") {
    // Cuerpo principal apoyado sobre su base (Z = 0)
    cuerpo_principal();
    // Tapa trasera al costado, apoyada plana sobre la cama (Z = 0)
    translate([ext_x + 12, 0, 0])
        rotate([-90, 0, 0])
            translate([0, -pared, 0])
                tapa_trasera();
}
