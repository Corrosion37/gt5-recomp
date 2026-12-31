// Made by GT5/scripts/settings_gen.py from GT5/config/settings.toml. Change that file, not this one.
// Included by gt5_menu_rows.cpp. Languages: en, zh, es, pt-br, fr, it, de, ru; 0: as in English.

extern "C" int gt5_autopilot_found(void);
extern "C" int gt5_bumps_found(void);
extern "C" int gt5_car_detail_found(void);
extern "C" int gt5_car_passes_found(void);
extern "C" int gt5_cardirt_found(void);
extern "C" int gt5_chasecam_found(void);
extern "C" int gt5_chaseswing_found(void);
extern "C" int gt5_cockpit_steady_found(void);
extern "C" int gt5_endurance_found(void);
extern "C" int gt5_engineer_found(void);
extern "C" int gt5_envshadow_found(void);
extern "C" int gt5_fineglass_found(void);
extern "C" int gt5_freecam_found(void);
extern "C" int gt5_hardcore_found(void);
extern "C" int gt5_hardmode_found(void);
extern "C" int gt5_headlamps_found(void);
extern "C" int gt5_headlamps_power_found(void);
extern "C" int gt5_hud_found(void);
extern "C" int gt5_menufill_found(void);
extern "C" int gt5_mirror_found(void);
extern "C" int gt5_orbit_found(void);
extern "C" int gt5_outside_fov_found(void);
extern "C" int gt5_passcard_found(void);
extern "C" int gt5_passcard_rows_found(void);
extern "C" int gt5_pspcars_found(void);
extern "C" int gt5_radar_found(void);
extern "C" int gt5_rain_found(void);
extern "C" int gt5_room_found(void);
extern "C" int gt5_showcar_found(void);
extern "C" int gt5_skip_found(void);
extern "C" int gt5_splitbots_found(void);
extern "C" int gt5_stdcockpit_found(void);
extern "C" int gt5_sunglare_found(void);
extern "C" int gt5_telemetry_found(void);
extern "C" int gt5_telemetry_race_found(void);
extern "C" int gt5_units_found(void);
extern "C" int gt5_vibration_found(void);
extern "C" int gt5_world_detail_found(void);
extern "C" int gt5_world_shadow_found(void);
extern "C" int ps3_display_wide(void);

namespace gt5m {

const char* const k_group_name[][LANGS] = {
    { "Picture", "图像", "Imagen", "Imagem", "Image", "Immagine", "Bild", "Изображение" },
    { "Shadows", "阴影", "Sombras", "Sombras", "Ombres", "Ombre", "Schatten", "Тени" },
    { "Cars", "车辆", "Coches", "Carros", "Voitures", "Auto", "Autos", "Машины" },
    { "Track", "赛道", "Circuito", "Pista", "Circuit", "Pista", "Strecke", "Трасса" },
    { "Race", "比赛", "Carrera", "Corrida", "Course", "Gara", "Rennen", "Заезд" },
    { "HUD" },
    { "Camera", "视角", "Cámara", "Câmera", "Caméra", "Visuale", "Kamera", "Камера" },
    { "Sound", "声音", "Sonido", "Som", "Son", "Audio", "Ton", "Звук" },
    { "Wheel", "方向盘", "Volante", "Volante", "Volant", "Volante", "Lenkrad", "Руль" },
    { "Controller", "手柄", "Mando", "Controle", "Manette", 0, 0, "Геймпад" },
    { "PC", "电脑", 0, 0, 0, 0, 0, "ПК" },
    { "Mods", "模组", 0, 0, 0, "Mod", 0, "Моды" },
};
enum Word { W_GRAPHICS, W_CONTROLS, W_GAME, W_ALL, W_CUSTOM, W_ON, W_OFF, W_0_SCREEN, W_NO_LIMIT, W_KEYBOARD };
const char* const k_word[][LANGS] = {
    { "Graphics", "画面", "Gráficos", "Gráficos", "Graphismes", "Grafica", "Grafik", "Графика" },
    { "Controls", "控制", "Controles", "Controles", "Commandes", "Comandi", "Steuerung", "Управление" },
    { "Game", "游戏", "Juego", "Jogo", "Jeu", "Gioco", "Spiel", "Игра" },
    { "All", "全部", "Todo", "Tudo", "Tout", "Tutto", "Alle", "Все" },
    { "Custom", "自定义", "Personalizada", "Personalizada", "Personnalisée", "Personalizzata", "Eigene", "Своё" },
    { "On", "开", "Sí", "Ligado", "Oui", "Sì", "Ein", "Вкл." },
    { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." },
    { "{0} (screen)", "{0}（屏幕）", "{0} (pantalla)", "{0} (tela)", "{0} (écran)", "{0} (schermo)", "{0} (Bildschirm)", "{0} (экран)" },
    { "No limit", "不限", "Sin límite", "Sem limite", "Sans limite", "Senza limite", "Unbegrenzt", "Без ограничений" },
    { "Keyboard", "键盘", "Teclado", "Teclado", "Clavier", "Tastiera", "Tastatur", "Клавиатура" },
};

const ListValue k_v0[] = {
    { "", { "Low", "低", "Baja", "Baixa", "Basse", "Bassa", "Niedrig", "Низкое" }, 0, "LD_SHADOWS=standard LD_REFLECTIONS=1 LD_TEX_DETAIL=half PS3_CAR_DETAIL=50 PS3_WORLD_DETAIL=50 PS3_DETAIL_DIST=100 PS3_SHADOW_DIST= PS3_NO_CROWD=1 PS3_CAR_NO_REFLECT=1 GT5_DETAIL= PS3_DRAW_DIST= PS3_SHADOW_CASCADES= PS3_SHADOW_REACH= PS3_SHADOW_RATE= PS3_SHADOW_FAR_RATE= PS3_CAR_NO_SHADOW= PS3_CAR_SHADOW_NEAR= PS3_CAR_SHADOW_DIST= PS3_CAR_SHADOW_FADE= PS3_CAR_SHADOW_ROUGH= PS3_LIGHT_SHADOWS= PS3_TRACK_SHADOWS= PS3_ENVMAP_RATE= PS3_NO_INTERIOR= PS3_WORLD_ROUGHEST= GT5_HEAVY_TRACKS= LD_TEX_FILTER= GT5_LOOK_PIXELS=", false },
    { "", { "Medium", "中", "Media", "Média", "Moyenne", "Media", "Mittel", "Среднее" }, 0, "LD_SHADOWS=standard LD_REFLECTIONS=2 LD_TEX_DETAIL= PS3_CAR_DETAIL= PS3_WORLD_DETAIL= PS3_DETAIL_DIST=100 PS3_SHADOW_DIST= PS3_NO_CROWD= PS3_CAR_NO_REFLECT= GT5_DETAIL= PS3_DRAW_DIST= PS3_SHADOW_CASCADES= PS3_SHADOW_REACH= PS3_SHADOW_RATE= PS3_SHADOW_FAR_RATE= PS3_CAR_NO_SHADOW= PS3_CAR_SHADOW_NEAR= PS3_CAR_SHADOW_DIST= PS3_CAR_SHADOW_FADE= PS3_CAR_SHADOW_ROUGH= PS3_LIGHT_SHADOWS= PS3_TRACK_SHADOWS= PS3_ENVMAP_RATE= PS3_NO_INTERIOR= PS3_WORLD_ROUGHEST= GT5_HEAVY_TRACKS= LD_TEX_FILTER= GT5_LOOK_PIXELS=", false },
    { "", { "High", "高", "Alta", "Alta", "Haute", "Alta", "Hoch", "Высокое" }, 0, "LD_SHADOWS=high LD_REFLECTIONS=4 LD_TEX_DETAIL= PS3_CAR_DETAIL= PS3_WORLD_DETAIL= PS3_DETAIL_DIST=150 PS3_SHADOW_DIST= PS3_NO_CROWD= PS3_CAR_NO_REFLECT= GT5_DETAIL= PS3_DRAW_DIST= PS3_SHADOW_CASCADES= PS3_SHADOW_REACH= PS3_SHADOW_RATE= PS3_SHADOW_FAR_RATE= PS3_CAR_NO_SHADOW= PS3_CAR_SHADOW_NEAR= PS3_CAR_SHADOW_DIST= PS3_CAR_SHADOW_FADE= PS3_CAR_SHADOW_ROUGH= PS3_LIGHT_SHADOWS= PS3_TRACK_SHADOWS= PS3_ENVMAP_RATE= PS3_NO_INTERIOR= PS3_WORLD_ROUGHEST= GT5_HEAVY_TRACKS= LD_TEX_FILTER= GT5_LOOK_PIXELS=", false },
    { "", { "Ultra", "极高", 0, 0, 0, 0, 0, "Ультра" }, 0, "LD_SHADOWS=ultra LD_REFLECTIONS=8|4 LD_TEX_DETAIL= PS3_CAR_DETAIL= PS3_WORLD_DETAIL= PS3_DETAIL_DIST=200 PS3_SHADOW_DIST= PS3_NO_CROWD= PS3_CAR_NO_REFLECT= GT5_DETAIL= PS3_DRAW_DIST= PS3_SHADOW_CASCADES= PS3_SHADOW_REACH= PS3_SHADOW_RATE= PS3_SHADOW_FAR_RATE= PS3_CAR_NO_SHADOW= PS3_CAR_SHADOW_NEAR= PS3_CAR_SHADOW_DIST= PS3_CAR_SHADOW_FADE= PS3_CAR_SHADOW_ROUGH= PS3_LIGHT_SHADOWS= PS3_TRACK_SHADOWS= PS3_ENVMAP_RATE= PS3_NO_INTERIOR= PS3_WORLD_ROUGHEST= GT5_HEAVY_TRACKS= LD_TEX_FILTER= GT5_LOOK_PIXELS=", false },
};
const ListValue k_v2[] = {
    { "|smaa|off|0|fxaa|msaa4", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "dlaa", { "DLAA" }, "rtx", 0, false },
    { "dlss_q", { "DLSS Quality", "DLSS 质量", "DLSS Calidad", "DLSS Qualidade", "DLSS Qualité", "DLSS Qualità", "DLSS Qualität", "DLSS Качество" }, "rtx", 0, false },
    { "dlss_b", { "DLSS Balanced", "DLSS 平衡", "DLSS Equilibrado", "DLSS Equilibrado", "DLSS Équilibré", "DLSS Bilanciato", "DLSS Ausgewogen", "DLSS Баланс" }, "rtx", 0, false },
    { "dlss_p", { "DLSS Performance", "DLSS 性能", "DLSS Rendimiento", "DLSS Desempenho", 0, "DLSS Prestazioni", "DLSS Leistung", "DLSS Производительность" }, "rtx", 0, false },
    { "dlss_u", { "DLSS Ultra Performance", "DLSS 超级性能", "DLSS Ultrarrendimiento", "DLSS Ultradesempenho", "DLSS Ultra-performance", "DLSS Ultra prestazioni", "DLSS Ultra-Leistung", "DLSS Ультрапроизводительность" }, "rtx", 0, false },
    { "dlss_c", { "DLSS" }, 0, 0, true },
    { "fsr_aa", { "FSR Native", "FSR 原生", "FSR Nativo", "FSR Nativo", "FSR Natif", "FSR Nativo", "FSR Nativ", "FSR Нативное" }, "fsr !rtx", 0, false },
    { "fsr_q", { "FSR Quality", "FSR 质量", "FSR Calidad", "FSR Qualidade", "FSR Qualité", "FSR Qualità", "FSR Qualität", "FSR Качество" }, "fsr !rtx", 0, false },
    { "fsr_b", { "FSR Balanced", "FSR 平衡", "FSR Equilibrado", "FSR Equilibrado", "FSR Équilibré", "FSR Bilanciato", "FSR Ausgewogen", "FSR Баланс" }, "fsr !rtx", 0, false },
    { "fsr_p", { "FSR Performance", "FSR 性能", "FSR Rendimiento", "FSR Desempenho", 0, "FSR Prestazioni", "FSR Leistung", "FSR Производительность" }, "fsr !rtx", 0, false },
    { "xess_aa", { "XeSS Native", "XeSS 原生", "XeSS Nativo", "XeSS Nativo", "XeSS Natif", "XeSS Nativo", "XeSS Nativ", "XeSS Нативное" }, 0, 0, true },
    { "xess_q", { "XeSS Quality", "XeSS 质量", "XeSS Calidad", "XeSS Qualidade", "XeSS Qualité", "XeSS Qualità", "XeSS Qualität", "XeSS Качество" }, "xess !rtx", 0, false },
    { "xess_b", { "XeSS Balanced", "XeSS 平衡", "XeSS Equilibrado", "XeSS Equilibrado", "XeSS Équilibré", "XeSS Bilanciato", "XeSS Ausgewogen", "XeSS Баланс" }, "xess !rtx", 0, false },
    { "xess_p", { "XeSS Performance", "XeSS 性能", "XeSS Rendimiento", "XeSS Desempenho", 0, "XeSS Prestazioni", "XeSS Leistung", "XeSS Производительность" }, "xess !rtx", 0, false },
};
const ListValue k_v4[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, "LD_FRAMEGEN=|0 LD_FRAMEGEN_MULT=|2|3|4", false },
    { "", { "2x" }, 0, "LD_FRAMEGEN=1 LD_FRAMEGEN_MULT=|2", false },
    { "", { "3x" }, "fg3", "LD_FRAMEGEN=1 LD_FRAMEGEN_MULT=3", false },
    { "", { "4x" }, "fg4", "LD_FRAMEGEN=1 LD_FRAMEGEN_MULT=4", false },
    { "", { "2x" }, "!fg3", "LD_FRAMEGEN=1 LD_FRAMEGEN_MULT=3|4", true },
    { "", { "3x" }, "fg3 !fg4", "LD_FRAMEGEN=1 LD_FRAMEGEN_MULT=4", true },
    { "", { "Replays", "回放", "Repeticiones", 0, 0, "Replay", "Wiederholungen", "Повторы" }, 0, "LD_FRAMEGEN=replay LD_FRAMEGEN_MULT=|2|3|4", true },
};
const ListValue k_v6[] = {
    { "borderless", { "Fullscreen", "全屏", "Pantalla completa", "Tela cheia", "Plein écran", "Schermo intero", "Vollbild", "Полный экран" }, 0, 0, false },
    { "windowed", { "Window", "窗口", "Ventana", "Janela", "Fenêtre", "Finestra", "Fenster", "Окно" }, 0, 0, false },
    { "max", { "Maximised", "最大化", "Maximizada", "Maximizada", "Agrandie", "Ingrandita", "Maximiert", "Развёрнутое" }, 0, 0, true },
};
const ListValue k_v8[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1", { "FPS" }, 0, 0, false },
    { "2", { "Details", "详细", "Detalles", "Detalhes", "Détails", "Dettagli", 0, "Подробно" }, 0, 0, false },
};
const ListValue k_v10[] = {
    { "", { "Gears", "换挡", "Marchas", "Marchas", "Vitesses", "Marce", "Gänge", "Передачи" }, 0, 0, false },
    { "drive", { "Throttle and brake", "油门和刹车", "Acelerador y freno", "Acelerador e freio", "Accélérateur et frein", "Acceleratore e freno", "Gas und Bremse", "Газ и тормоз" }, 0, 0, false },
};
const ListValue k_v11[] = {
    { "", { "PlayStation" }, 0, 0, false },
    { "xbox", { "Xbox" }, 0, 0, false },
    { "keys", { "Keyboard", "键盘", "Teclado", "Teclado", "Clavier", "Tastiera", "Tastatur", "Клавиатура" }, 0, 0, false },
    { "auto", { "Automatic", "自动", "Automático", "Automático", "Automatique", "Automatico", "Automatisch", "Автоматически" }, 0, 0, true },
};
const ListValue k_v20[] = {
    { "-10", { "-10°" }, 0, "PS3_COCKPIT_FOV=-10", false },
    { "-5", { "-5°" }, 0, "PS3_COCKPIT_FOV=-5", false },
    { "|0", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, "PS3_COCKPIT_FOV=", false },
    { "5", { "+5°" }, 0, "PS3_COCKPIT_FOV=5", false },
    { "10", { "+10°" }, 0, "PS3_COCKPIT_FOV=10", false },
    { "15", { "+15°" }, 0, "PS3_COCKPIT_FOV=15", false },
    { "20", { "+20°" }, 0, "PS3_COCKPIT_FOV=20", false },
    { "25", { "+25°" }, 0, "PS3_COCKPIT_FOV=25", false },
    { "30", { "+30°" }, 0, "PS3_COCKPIT_FOV=30", false },
    { "40", { "+40°" }, 0, "PS3_COCKPIT_FOV=40", false },
};
const ListValue k_v21[] = {
    { "50", { "50 %" }, 0, 0, false },
    { "60", { "60 %" }, 0, 0, false },
    { "70", { "70 %" }, 0, 0, false },
    { "80", { "80 %" }, 0, 0, false },
    { "90", { "90 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
    { "110", { "110 %" }, 0, 0, false },
    { "125", { "125 %" }, 0, 0, false },
    { "150", { "150 %" }, 0, 0, false },
    { "200", { "200 %" }, 0, 0, false },
};
const ListValue k_v22[] = {
    { "|gt5", { "Full", "完整", "Completo", "Completo", "Complet", "Completo", "Vollständig", "Полный" }, 0, 0, false },
    { "clean", { "No driver list", "无车手列表", "Sin lista de pilotos", "Sem lista de pilotos", "Sans liste des pilotes", "Senza elenco piloti", "Ohne Fahrerliste", "Без списка гонщиков" }, 0, 0, false },
    { "photo", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "corner", { "Corner meter", "仪表在角落", "Velocímetro en la esquina", "Velocímetro no canto", "Compteur dans le coin", "Tachimetro nell'angolo", "Tacho in der Ecke", "Спидометр в углу" }, 0, 0, true },
    { "widecentre", { "Centred", "居中", "Centrado", "Centralizado", "Centré", "Centrato", "Mittig", "По центру" }, 0, 0, true },
};
const ListValue k_v23[] = {
    { "once", { "Once", "一次", "Una vez", "Uma vez", "Une fois", "Una volta", "Einmal", "Один раз" }, 0, 0, false },
    { "", { "Always", "始终", "Siempre", "Sempre", "Toujours", "Sempre", "Immer", "Всегда" }, 0, 0, false },
    { "1", { "Never", "从不", "Nunca", "Nunca", "Jamais", "Mai", "Nie", "Никогда" }, 0, 0, false },
};
const ListValue k_v24[] = {
    { "", { "mph, hp", 0, 0, 0, 0, 0, 0, "миль/ч, hp" }, "lang=en|en-gb|fi|sv|da|no|tr", "GT5_UNIT_SPEED=|mph GT5_UNIT_POWER=|hp GT5_UNIT_TORQUE=|ftlb", false },
    { "", { "km/h, kW", 0, 0, 0, 0, 0, 0, "км/ч, кВт" }, "lang=de|ru", "GT5_UNIT_SPEED=|kmh GT5_UNIT_POWER=|kw GT5_UNIT_TORQUE=|nm", false },
    { "", { "km/h, PS", 0, 0, 0, "km/h, ch", "km/h, CV", 0, "км/ч, PS" }, "!lang=en|en-gb|fi|sv|da|no|tr|de|ru", "GT5_UNIT_SPEED=|kmh GT5_UNIT_POWER=|ps|cv|ch GT5_UNIT_TORQUE=|kgfm", false },
    { "", { "km/h, PS", 0, 0, 0, "km/h, ch", "km/h, CV", 0, "км/ч, PS" }, "lang=en|en-gb|fi|sv|da|no|tr|de|ru", "GT5_UNIT_SPEED=kmh GT5_UNIT_POWER=ps|cv|ch GT5_UNIT_TORQUE=kgfm", false },
    { "", { "km/h, kW", 0, 0, 0, 0, 0, 0, "км/ч, кВт" }, "!lang=de|ru", "GT5_UNIT_SPEED=kmh GT5_UNIT_POWER=kw GT5_UNIT_TORQUE=nm", false },
    { "", { "mph, hp", 0, 0, 0, 0, 0, 0, "миль/ч, hp" }, "!lang=en|en-gb|fi|sv|da|no|tr", "GT5_UNIT_SPEED=mph GT5_UNIT_POWER=hp GT5_UNIT_TORQUE=ftlb", false },
    { "", { "km/h, hp", 0, 0, 0, 0, 0, 0, "км/ч, hp" }, 0, "GT5_UNIT_SPEED=kmh GT5_UNIT_POWER=hp GT5_UNIT_TORQUE=ftlb", false },
};
const ListValue k_v26[] = {
    { "|smaa|fxaa|msaa4", { "SMAA" }, 0, 0, false },
    { "off|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
};
const ListValue k_v27[] = {
    { "1", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "2", { "2x" }, 0, 0, false },
    { "4", { "4x" }, 0, 0, false },
    { "8", { "8x" }, 0, 0, false },
    { "16|", { "16x" }, 0, 0, false },
};
const ListValue k_v28[] = {
    { "quarter", { "Low", "低", "Baja", "Baixa", "Basse", "Bassa", "Niedrig", "Низкое" }, 0, 0, false },
    { "half", { "Medium", "中", "Media", "Média", "Moyenne", "Media", "Mittel", "Среднее" }, 0, 0, false },
    { "", { "High", "高", "Alta", "Alta", "Haute", "Alta", "Hoch", "Высокое" }, 0, 0, false },
    { "eighth", { "Very low", "很低", "Muy baja", "Muito baixa", "Très basse", "Molto bassa", "Sehr niedrig", "Очень низкое" }, 0, 0, true },
};
const ListValue k_v31[] = {
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "vivid", { "Vivid", "鲜艳", "Vivo", "Vivo", "Vif", "Vivido", "Kräftig", "Сочный" }, 0, 0, false },
    { "warm", { "Warm", "暖色", "Cálido", "Quente", "Chaud", "Caldo", 0, "Тёплый" }, 0, 0, false },
    { "cool", { "Cool", "冷色", "Frío", "Frio", "Froid", "Freddo", "Kühl", "Холодный" }, 0, 0, false },
    { "soft", { "Soft", "柔和", "Suave", "Suave", "Doux", "Morbido", "Weich", "Мягкий" }, 0, 0, false },
    { "mono", { "Black and white", "黑白", "Blanco y negro", "Preto e branco", "Noir et blanc", "Bianco e nero", "Schwarzweiß", "Чёрно-белый" }, 0, 0, false },
    { "film", { "Film", "胶片", "Cine", "Filme", 0, "Pellicola", 0, "Плёнка" }, 0, 0, false },
    { "dramatic", { "Dramatic", "浓烈", "Dramático", "Dramático", "Dramatique", "Drammatico", "Dramatisch", "Драматичный" }, 0, 0, false },
    { "faded", { "Faded", "褪色", "Desvaído", "Desbotado", "Délavé", "Sbiadito", "Verblasst", "Выцветший" }, 0, 0, false },
    { "vintage", { "Vintage", "复古", 0, 0, 0, 0, 0, "Винтаж" }, 0, 0, false },
    { "bleach", { "Bleach bypass", "漂白效果", 0, 0, "Sans blanchiment", 0, "Bleach Bypass" }, 0, 0, false },
    { "golden", { "Golden hour", "黄金时刻", "Hora dorada", "Hora dourada", "Heure dorée", "Ora d'oro", "Goldene Stunde", "Золотой час" }, 0, 0, false },
    { "night", { "Night", "夜间", "Noche", "Noite", "Nuit", "Notte", "Nacht", "Ночной" }, 0, 0, false },
    { "teal", { "Teal and orange", "青橙", "Azul y naranja", "Azul e laranja", "Bleu et orange", "Blu e arancio", "Türkis und Orange", "Бирюза и оранж" }, 0, 0, false },
    { "console", { "Old console", "老游戏机", "Consola antigua", "Console antigo", "Vieille console", "Vecchia console", "Alte Konsole", "Старая приставка" }, 0, 0, false },
};
const ListValue k_v36[] = {
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "30", { "+30 %" }, 0, 0, false },
    { "60", { "+60 %" }, 0, 0, false },
    { "100", { "+100 %" }, 0, 0, false },
};
const ListValue k_v37[] = {
    { "0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "25", { "25 %" }, 0, 0, false },
    { "50", { "50 %" }, 0, 0, false },
    { "75", { "75 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
};
const ListValue k_v38[] = {
    { "standard", { "1024" }, 0, 0, false },
    { "high|2", { "2048" }, 0, 0, false },
    { "ultra|4", { "4096" }, 0, 0, false },
};
const ListValue k_v42[] = {
    { "10", { "10 %" }, 0, 0, false },
    { "20", { "20 %" }, 0, 0, false },
    { "35", { "35 %" }, 0, 0, false },
    { "50", { "50 %" }, 0, 0, false },
    { "70", { "70 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
    { "140", { "140 %" }, 0, 0, false },
    { "200", { "200 %" }, 0, 0, false },
};
const ListValue k_v43[] = {
    { "1", { "Low", "低", "Baja", "Baixa", "Basse", "Bassa", "Niedrig", "Низкое" }, 0, 0, false },
    { "2", { "Medium", "中", "Media", "Média", "Moyenne", "Media", "Mittel", "Среднее" }, 0, 0, false },
    { "4", { "High", "高", "Alta", "Alta", "Haute", "Alta", "Hoch", "Высокое" }, 0, 0, false },
    { "8", { "Ultra", "极高", 0, 0, 0, 0, 0, "Ультра" }, 0, 0, false },
};
const ListValue k_v47[] = {
    { "|0", { "Automatic", "自动", "Automático", "Automático", "Automatique", "Automatico", "Automatisch", "Автоматически" }, 0, 0, false },
    { "1", { "On, your car", "开，自己的车", "Sí, tu coche", "Ligado, seu carro", "Oui, votre voiture", "Sì, la tua auto", "Ein, eigenes Auto", "Вкл., своя машина" }, 0, 0, false },
    { "2", { "On, all cars", "开，所有车辆", "Sí, todos los coches", "Ligado, todos os carros", "Oui, toutes les voitures", "Sì, tutte le auto", "Ein, alle Autos", "Вкл., все машины" }, 0, 0, false },
};
const ListValue k_v48[] = {
    { "|100", { "100 %" }, 0, 0, false },
    { "300", { "300 %" }, 0, 0, false },
    { "600", { "600 %" }, 0, 0, false },
    { "1000", { "1000 %" }, 0, 0, false },
};
const ListValue k_v49[] = {
    { "10", { "10 %" }, 0, 0, false },
    { "20", { "20 %" }, 0, 0, false },
    { "35", { "35 %" }, 0, 0, false },
    { "50", { "50 %" }, 0, 0, false },
    { "70", { "70 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
    { "140", { "140 %" }, 0, 0, false },
    { "200", { "200 %" }, 0, 0, false },
};
const ListValue k_v50[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1", { "Low", "低", "Baja", "Baixa", "Basse", "Bassa", "Niedrig", "Низкое" }, 0, 0, false },
    { "2", { "Medium", "中", "Media", "Média", "Moyenne", "Media", "Mittel", "Среднее" }, 0, 0, false },
    { "3", { "High", "高", "Alta", "Alta", "Haute", "Alta", "Hoch", "Высокое" }, 0, 0, false },
};
const ListValue k_v51[] = {
    { "25", { "25 %" }, 0, 0, false },
    { "50", { "50 %" }, 0, 0, false },
    { "75", { "75 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
};
const ListValue k_v53[] = {
    { "4", { "4" }, 0, 0, false },
    { "6", { "6" }, 0, 0, false },
    { "8", { "8" }, 0, 0, false },
    { "12", { "12" }, 0, 0, false },
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
};
const ListValue k_v54[] = {
    { "1", { "1" }, 0, 0, false },
    { "3", { "3" }, 0, 0, false },
    { "5", { "5" }, 0, 0, false },
    { "x0.5", { "Half", "一半", "Mitad", "Metade", "Moitié", "Metà", "Halb", "Вдвое меньше" }, 0, 0, false },
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "x2", { "Double", "两倍", "Doble", "Dobro", 0, "Doppio", "Doppelt", "Вдвое больше" }, 0, 0, false },
};
const ListValue k_v55[] = {
    { "30", { "30 min", 0, 0, 0, 0, 0, 0, "30 мин" }, 0, 0, false },
    { "60", { "1 h", 0, 0, 0, 0, 0, 0, "1 ч" }, 0, 0, false },
    { "120", { "2 h", 0, 0, 0, 0, 0, 0, "2 ч" }, 0, 0, false },
    { "240", { "4 h", 0, 0, 0, 0, 0, 0, "4 ч" }, 0, 0, false },
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
};
const ListValue k_v57[] = {
    { "", { "50 %" }, 0, "GT5_GRIP_COMFORT=50 GT5_GRIP_SPORTS=50 GT5_GRIP_RACING=50", false },
    { "", { "70 %" }, 0, "GT5_GRIP_COMFORT=70 GT5_GRIP_SPORTS=70 GT5_GRIP_RACING=70", false },
    { "", { "80 %" }, 0, "GT5_GRIP_COMFORT=80 GT5_GRIP_SPORTS=80 GT5_GRIP_RACING=80", false },
    { "", { "90 %" }, 0, "GT5_GRIP_COMFORT=90 GT5_GRIP_SPORTS=90 GT5_GRIP_RACING=90", false },
    { "", { "100 %" }, 0, "GT5_GRIP_COMFORT=|100 GT5_GRIP_SPORTS=|100 GT5_GRIP_RACING=|100", false },
    { "", { "110 %" }, 0, "GT5_GRIP_COMFORT=110 GT5_GRIP_SPORTS=110 GT5_GRIP_RACING=110", false },
    { "", { "120 %" }, 0, "GT5_GRIP_COMFORT=120 GT5_GRIP_SPORTS=120 GT5_GRIP_RACING=120", false },
    { "", { "130 %" }, 0, "GT5_GRIP_COMFORT=130 GT5_GRIP_SPORTS=130 GT5_GRIP_RACING=130", false },
    { "", { "140 %" }, 0, "GT5_GRIP_COMFORT=140 GT5_GRIP_SPORTS=140 GT5_GRIP_RACING=140", false },
    { "", { "150 %" }, 0, "GT5_GRIP_COMFORT=150 GT5_GRIP_SPORTS=150 GT5_GRIP_RACING=150", false },
    { "", { "175 %" }, 0, "GT5_GRIP_COMFORT=175 GT5_GRIP_SPORTS=175 GT5_GRIP_RACING=175", false },
    { "", { "200 %" }, 0, "GT5_GRIP_COMFORT=200 GT5_GRIP_SPORTS=200 GT5_GRIP_RACING=200", false },
};
const ListValue k_v58[] = {
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "dials", { "Round", "圆形", "Redondo", "Redondo", "Rond", "Rotondo", "Rund", "Круглый" }, 0, 0, false },
    { "digital", { "Digital", "数字", 0, 0, "Numérique", "Digitale", 0, "Цифровой" }, 0, 0, false },
};
const ListValue k_v59[] = {
    { "", { "16:9" }, 0, 0, false },
    { "half", { "Between", "折中", "Intermedio", "Intermediário", "Intermédiaire", "Intermedia", "Dazwischen", "Средняя" }, 0, 0, false },
    { "1", { "Screen", "屏幕", "Pantalla", "Tela", "Écran", "Schermo", "Bildschirm", "По экрану" }, 0, 0, false },
};
const ListValue k_v60[] = {
    { "0", { "16:9" }, 0, 0, false },
    { "|1", { "Screen", "屏幕", "Pantalla", "Tela", "Écran", "Schermo", "Bildschirm", "По экрану" }, 0, 0, false },
};
const ListValue k_v67[] = {
    { "", { "Drivers", "车手", "Pilotos", "Pilotos", "Pilotes", "Piloti", "Fahrer", "Гонщики" }, 0, 0, false },
    { "cars", { "Cars", "车辆", "Coches", "Carros", "Voitures", "Auto", "Autos", "Машины" }, 0, 0, false },
};
const ListValue k_v69[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "near", { "Near cars", "靠近车辆时", "Cerca de coches", "Perto de carros", "Près des voitures", "Vicino alle auto", "Nahe Autos", "Машины рядом" }, 0, 0, false },
    { "1", { "On", "开", "Sí", "Ligado", "Oui", "Sì", "Ein", "Вкл." }, 0, 0, false },
};
const ListValue k_v70[] = {
    { "", { "Round", "圆形", "Redondo", "Redondo", "Rond", "Rotondo", "Rund", "Круглый" }, 0, 0, false },
    { "cross", { "Crosshair", "十字线", "Cruz", "Cruz", "Croix", "Croce", "Fadenkreuz", "Перекрестие" }, 0, 0, false },
    { "minimal", { "Only cars", "仅车辆", "Solo coches", "Só carros", "Voitures seules", "Solo auto", "Nur Autos", "Только машины" }, 0, 0, false },
};
const ListValue k_v71[] = {
    { "", { "Left", "左侧", "Izquierda", "Esquerda", "Gauche", "Sinistra", "Links", "Слева" }, 0, "GT5_HUD_RADAR_X= GT5_HUD_RADAR_Y=", false },
    { "right", { "Right", "右侧", "Derecha", "Direita", "Droite", "Destra", "Rechts", "Справа" }, 0, "GT5_HUD_RADAR_X= GT5_HUD_RADAR_Y=", false },
    { "bottom", { "Bottom", "下方", "Abajo", "Embaixo", "Bas", "In basso", "Unten", "Внизу" }, 0, "GT5_HUD_RADAR_X= GT5_HUD_RADAR_Y=", false },
    { "top", { "Top", "上方", "Arriba", "Em cima", "Haut", "In alto", "Oben", "Вверху" }, 0, "GT5_HUD_RADAR_X= GT5_HUD_RADAR_Y=", false },
    { "custom", { "Custom", "自定义", "Personalizada", "Personalizada", "Personnalisée", "Personalizzata", "Eigene", "Своё" }, 0, 0, true },
};
const ListValue k_v72[] = {
    { "75", { "75 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
    { "140", { "140 %" }, 0, 0, false },
    { "200", { "200 %" }, 0, 0, false },
    { "300", { "300 %" }, 0, 0, false },
};
const ListValue k_v73[] = {
    { "10", { "10 m" }, 0, 0, false },
    { "15", { "15 m" }, 0, 0, false },
    { "|20", { "20 m" }, 0, 0, false },
    { "30", { "30 m" }, 0, 0, false },
    { "50", { "50 m" }, 0, 0, false },
    { "80", { "80 m" }, 0, 0, false },
};
const ListValue k_v74[] = {
    { "-10", { "-10°" }, 0, 0, false },
    { "-5", { "-5°" }, 0, 0, false },
    { "|0", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "5", { "+5°" }, 0, 0, false },
    { "10", { "+10°" }, 0, 0, false },
    { "15", { "+15°" }, 0, 0, false },
    { "20", { "+20°" }, 0, 0, false },
    { "25", { "+25°" }, 0, 0, false },
    { "30", { "+30°" }, 0, 0, false },
    { "40", { "+40°" }, 0, 0, false },
};
const ListValue k_v75[] = {
    { "-30", { "-30 cm", 0, 0, 0, 0, 0, 0, "-30 см" }, 0, 0, false },
    { "-20", { "-20 cm", 0, 0, 0, 0, 0, 0, "-20 см" }, 0, 0, false },
    { "-10", { "-10 cm", 0, 0, 0, 0, 0, 0, "-10 см" }, 0, 0, false },
    { "-5", { "-5 cm", 0, 0, 0, 0, 0, 0, "-5 см" }, 0, 0, false },
    { "|0", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "5", { "+5 cm", 0, 0, 0, 0, 0, 0, "+5 см" }, 0, 0, false },
    { "10", { "+10 cm", 0, 0, 0, 0, 0, 0, "+10 см" }, 0, 0, false },
    { "20", { "+20 cm", 0, 0, 0, 0, 0, 0, "+20 см" }, 0, 0, false },
    { "30", { "+30 cm", 0, 0, 0, 0, 0, 0, "+30 см" }, 0, 0, false },
};
const ListValue k_v76[] = {
    { "-10", { "-10 cm", 0, 0, 0, 0, 0, 0, "-10 см" }, 0, 0, false },
    { "-5", { "-5 cm", 0, 0, 0, 0, 0, 0, "-5 см" }, 0, 0, false },
    { "|0", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "5", { "+5 cm", 0, 0, 0, 0, 0, 0, "+5 см" }, 0, 0, false },
    { "10", { "+10 cm", 0, 0, 0, 0, 0, 0, "+10 см" }, 0, 0, false },
};
const ListValue k_v77[] = {
    { "0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "25", { "25 %" }, 0, 0, false },
    { "50", { "50 %" }, 0, 0, false },
    { "75", { "75 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
};
const ListValue k_v79[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1", { "Low", "低", "Baja", "Baixa", "Basse", "Bassa", "Niedrig", "Низкое" }, 0, 0, false },
    { "2", { "Medium", "中", "Media", "Média", "Moyenne", "Media", "Mittel", "Среднее" }, 0, 0, false },
    { "3", { "High", "高", "Alta", "Alta", "Haute", "Alta", "Hoch", "Высокое" }, 0, 0, false },
};
const ListValue k_v80[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "10", { "10°" }, 0, 0, false },
    { "20", { "20°" }, 0, 0, false },
    { "30", { "30°" }, 0, 0, false },
    { "45", { "45°" }, 0, 0, false },
    { "60", { "60°" }, 0, 0, false },
};
const ListValue k_v81[] = {
    { "50", { "50 %" }, 0, 0, false },
    { "60", { "60 %" }, 0, 0, false },
    { "70", { "70 %" }, 0, 0, false },
    { "80", { "80 %" }, 0, 0, false },
    { "90", { "90 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
    { "110", { "110 %" }, 0, 0, false },
    { "125", { "125 %" }, 0, 0, false },
    { "150", { "150 %" }, 0, 0, false },
    { "200", { "200 %" }, 0, 0, false },
};
const ListValue k_v82[] = {
    { "|0", { "Normal", "普通", 0, 0, 0, "Normale", 0, "Обычное" }, 0, 0, false },
    { "1", { "Loose", "松", "Suelto", "Solto", "Souple", "Morbido", "Locker", "Свободное" }, 0, 0, false },
    { "2", { "Looser", "更松", "Más suelto", "Mais solto", "Plus souple", "Più morbido", "Lockerer", "Свободнее" }, 0, 0, false },
};
const ListValue k_v84[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1", { "This PC", "本机", "Este PC", "Este PC", "Ce PC", "Questo PC", "Dieser PC", "Этот ПК" }, 0, 0, false },
    { "2", { "Network", "网络", "Red", "Rede", "Réseau", "Rete", "Netzwerk", "Сеть" }, 0, 0, false },
};
const ListValue k_v86[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1.4", { "f/1.4" }, 0, 0, false },
    { "2", { "f/2" }, 0, 0, false },
    { "2.8", { "f/2.8" }, 0, 0, false },
    { "4", { "f/4" }, 0, 0, false },
    { "5.6", { "f/5.6" }, 0, 0, false },
    { "8", { "f/8" }, 0, 0, false },
    { "11", { "f/11" }, 0, 0, false },
    { "16", { "f/16" }, 0, 0, false },
};
const ListValue k_v87[] = {
    { "", { "Screen", "屏幕", "Pantalla", "Tela", "Écran", "Schermo", "Bildschirm", "По экрану" }, 0, 0, false },
    { "4:5", { "4:5" }, 0, 0, false },
    { "1:1", { "1:1" }, 0, 0, false },
    { "3:2", { "3:2" }, 0, 0, false },
    { "16:9", { "16:9" }, 0, 0, false },
    { "21:9", { "21:9" }, 0, 0, false },
    { "9:16", { "9:16" }, 0, 0, false },
};
const ListValue k_v88[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "white", { "White", "白色", "Blanco", "Branca", "Blanche", "Bianco", "Weiß", "Белая" }, 0, 0, false },
    { "black", { "Black", "黑色", "Negro", "Preta", "Noire", "Nero", "Schwarz", "Чёрная" }, 0, 0, false },
    { "gallery", { "Wide", "宽", "Ancho", "Larga", "Large", "Largo", "Breit", "Широкая" }, 0, 0, false },
};
const ListValue k_v89[] = {
    { "|2", { "Stereo", "立体声", "Estéreo", "Estéreo", "Stéréo", 0, 0, "Стерео" }, 0, 0, false },
    { "6", { "5.1" }, 0, 0, false },
    { "8", { "7.1" }, 0, 0, false },
};
const ListValue k_v95[] = {
    { "|1", { "Everywhere", "所有场合", "En todas partes", "Em todo lugar", "Partout", "Ovunque", "Überall", "Везде" }, 0, 0, false },
    { "0", { "As the game's options say", "按游戏内选项", "Según las opciones del juego", "Conforme as opções do jogo", "Selon les options du jeu", "Come nelle opzioni del gioco", "Wie im Spiel eingestellt", "Как в настройках игры" }, 0, 0, false },
};
const ListValue k_v97[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1", { "Fades away", "自动消失", "Desaparece", "Desaparece", "Disparaît", "Scompare", "Blendet aus", "Исчезает" }, 0, 0, false },
    { "stay", { "Stays on screen", "一直显示", "Siempre visible", "Sempre visível", "Toujours visible", "Sempre visibile", "Bleibt stehen", "Всегда на экране" }, 0, 0, false },
};
const ListValue k_v98[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "light", { "Lights", "灯光", "Luces", "Luzes", "Lumières", "Luci", "Lichter", "Огни" }, 0, 0, false },
    { "beep", { "Notes", "提示音", "Tonos", "Tons", 0, "Note", "Töne", "Ноты" }, 0, 0, false },
    { "voice", { "Voice", "语音", "Voz", "Voz", "Voix", "Voce", "Stimme", "Голос" }, 0, 0, false },
};
const ListValue k_v100[] = {
    { "270", { "270°" }, 0, 0, false },
    { "540", { "540°" }, 0, 0, false },
    { "720", { "720°" }, 0, 0, false },
    { "|900", { "900°" }, 0, 0, false },
    { "1080", { "1080°" }, 0, 0, false },
};
const ListValue k_v103[] = {
    { "", { "Logitech G27" }, 0, 0, false },
    { "dfgt", { "Driving Force GT" }, 0, 0, false },
};
const ListValue k_v104[] = {
    { "|0", { "Fades", "减弱", "Se atenúa", "Enfraquece", "S'atténue", "Si attenua", "Wird schwächer", "Ослабевает" }, 0, 0, false },
    { "1", { "Stays strong", "保持强度", "Sigue fuerte", "Continua forte", "Reste forte", "Resta forte", "Bleibt stark", "Остаётся сильной" }, 0, 0, false },
};
const ListValue k_v108[] = {
    { "50", { "50 %" }, 0, 0, false },
    { "|75", { "75 %" }, 0, 0, false },
    { "100", { "100 %" }, 0, 0, false },
};
const ListValue k_v109[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "light", { "Light", "轻", "Ligera", "Leve", "Légère", "Leggera", "Leicht", "Слабое" }, 0, 0, false },
    { "strong", { "Strong", "强", "Fuerte", "Forte", "Forte", "Forte", "Stark", "Сильное" }, 0, 0, false },
};
const ListValue k_v114[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "50", { "Slow", "慢", "Lento", "Lento", "Lent", "Lento", "Langsam", "Медленное" }, 0, 0, false },
    { "100", { "Medium", "中", "Media", "Média", "Moyenne", "Media", "Mittel", "Среднее" }, 0, 0, false },
    { "200", { "Fast", "快", "Rápido", "Rápido", "Rapide", "Veloce", "Schnell", "Быстрое" }, 0, 0, false },
};
const ListValue k_v117[] = {
    { "", { "Select + Start" }, 0, 0, false },
    { "l3r3", { "L3 + R3" }, 0, 0, false },
    { "guide", { "PS or Xbox button", "PS 键或 Xbox 键", "Botón PS o Xbox", "Botão PS ou Xbox", "Bouton PS ou Xbox", "Tasto PS o Xbox", "PS- oder Xbox-Taste", "Кнопка PS или Xbox" }, 0, 0, false },
    { "off", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
};
const ListValue k_v118[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1", { "Hold Select", "按住 Select", "Mantener Select", "Segurar Select", "Maintenir Select", "Tenere premuto Select", "Select halten", "Удерживать Select" }, 0, 0, false },
};
const ListValue k_v119[] = {
    { "|dx12", { "DirectX 12" }, 0, 0, false },
    { "vulkan", { "Vulkan" }, 0, 0, false },
};
const ListValue k_v120[] = {
    { "|1|2|3", { "On", "开", "Sí", "Ligado", "Oui", "Sì", "Ein", "Вкл." }, 0, 0, false },
    { "0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
};
const ListValue k_v121[] = {
    { "", { "Automatic", "自动", "Automático", "Automático", "Automatique", "Automatico", "Automatisch", "Автоматически" }, 0, 0, false },
    { "ae", { "AE" }, 0, 0, false },
    { "ar", { "AR" }, 0, 0, false },
    { "at", { "AT" }, 0, 0, false },
    { "au", { "AU" }, 0, 0, false },
    { "be", { "BE" }, 0, 0, false },
    { "bg", { "BG" }, 0, 0, false },
    { "bh", { "BH" }, 0, 0, false },
    { "br", { "BR" }, 0, 0, false },
    { "ca", { "CA" }, 0, 0, false },
    { "ch", { "CH" }, 0, 0, false },
    { "cl", { "CL" }, 0, 0, false },
    { "co", { "CO" }, 0, 0, false },
    { "cy", { "CY" }, 0, 0, false },
    { "cz", { "CZ" }, 0, 0, false },
    { "de", { "DE" }, 0, 0, false },
    { "dk", { "DK" }, 0, 0, false },
    { "es", { "ES" }, 0, 0, false },
    { "fi", { "FI" }, 0, 0, false },
    { "fr", { "FR" }, 0, 0, false },
    { "gb", { "GB" }, 0, 0, false },
    { "gr", { "GR" }, 0, 0, false },
    { "hk", { "HK" }, 0, 0, false },
    { "hr", { "HR" }, 0, 0, false },
    { "hu", { "HU" }, 0, 0, false },
    { "id", { "ID" }, 0, 0, false },
    { "ie", { "IE" }, 0, 0, false },
    { "il", { "IL" }, 0, 0, false },
    { "in", { "IN" }, 0, 0, false },
    { "is", { "IS" }, 0, 0, false },
    { "it", { "IT" }, 0, 0, false },
    { "jp", { "JP" }, 0, 0, false },
    { "kr", { "KR" }, 0, 0, false },
    { "kw", { "KW" }, 0, 0, false },
    { "lb", { "LB" }, 0, 0, false },
    { "lu", { "LU" }, 0, 0, false },
    { "mc", { "MC" }, 0, 0, false },
    { "mt", { "MT" }, 0, 0, false },
    { "mx", { "MX" }, 0, 0, false },
    { "my", { "MY" }, 0, 0, false },
    { "nl", { "NL" }, 0, 0, false },
    { "no", { "NO" }, 0, 0, false },
    { "nz", { "NZ" }, 0, 0, false },
    { "om", { "OM" }, 0, 0, false },
    { "pe", { "PE" }, 0, 0, false },
    { "ph", { "PH" }, 0, 0, false },
    { "pl", { "PL" }, 0, 0, false },
    { "pt", { "PT" }, 0, 0, false },
    { "qa", { "QA" }, 0, 0, false },
    { "ro", { "RO" }, 0, 0, false },
    { "ru", { "RU" }, 0, 0, false },
    { "sa", { "SA" }, 0, 0, false },
    { "se", { "SE" }, 0, 0, false },
    { "sg", { "SG" }, 0, 0, false },
    { "si", { "SI" }, 0, 0, false },
    { "sk", { "SK" }, 0, 0, false },
    { "th", { "TH" }, 0, 0, false },
    { "tr", { "TR" }, 0, 0, false },
    { "tw", { "TW" }, 0, 0, false },
    { "us", { "US" }, 0, 0, false },
    { "vn", { "VN" }, 0, 0, false },
    { "za", { "ZA" }, 0, 0, false },
};
const ListValue k_v122[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "dirt", { "DiRT Rally" }, 0, 0, false },
    { "outgauge", { "OutGauge" }, 0, 0, false },
    { "gt7", { "Gran Turismo 7" }, 0, 0, false },
};
const ListValue k_v127[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "important", { "Important", "重要信息", "Lo importante", "Importante", "Essentiel", "Essenziale", "Wichtiges", "Важное" }, 0, 0, false },
    { "talkative", { "Everything", "全部", "Todo", "Tudo", "Tout", "Tutto", "Alles", "Всё" }, 0, 0, false },
};
const ListValue k_v128[] = {
    { "", { "On screen", "屏幕显示", "En pantalla", "Na tela", "À l'écran", "Sullo schermo", "Auf dem Bild", "На экране" }, 0, 0, false },
    { "voice", { "Voice", "语音", "Voz", "Voz", "Voix", "Voce", "Stimme", "Голос" }, 0, 0, false },
    { "both", { "Both", "两者", "Ambos", "Ambos", "Les deux", "Entrambi", "Beides", "И то и другое" }, 0, 0, false },
};
const ListValue k_v129[] = {
    { "|100", { "100 %" }, 0, 0, false },
    { "150", { "150 %" }, 0, 0, false },
    { "200", { "200 %" }, 0, 0, false },
    { "300", { "300 %" }, 0, 0, false },
};
const ListValue k_v131[] = {
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "changing", { "May rain", "可能下雨", "Puede llover", "Pode chover", "Pluie possible", "Pioggia possibile", "Regen möglich", "Возможен дождь" }, 0, 0, false },
    { "rain", { "Rain", "雨天", "Lluvia", "Chuva", "Pluie", "Pioggia", "Regen", "Дождь" }, 0, 0, false },
};
const ListValue k_v132[] = {
    { "|0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "1", { "Hard", "困难", "Difícil", "Difícil", "Difficile", "Difficile", "Hart", "Сложно" }, 0, 0, false },
    { "2", { "Brutal", "残酷", 0, 0, 0, "Brutale", 0, "Жестоко" }, 0, 0, false },
};
const ListValue k_v134[] = {
    { "", { "50" }, 0, 0, false },
    { "100", { "100" }, 0, 0, false },
    { "200", { "200" }, 0, 0, false },
    { "400", { "400" }, 0, 0, false },
};
const ListValue k_v137[] = {
    { "", { "As the host", "跟随主机", "Como el anfitrión", "Como o anfitrião", "Comme l'hôte", "Come l'host", "Wie der Host", "Как у хоста" }, 0, 0, false },
    { "off", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "tag", { "Tag", "抓人", "Pilla-pilla", "Pega-pega", "Chat perché", "Acchiapparella", "Fangen", "Салки" }, 0, 0, false },
    { "hide", { "Hide and seek", "捉迷藏", "Escondite", "Esconde-esconde", "Cache-cache", "Nascondino", "Verstecken", "Прятки" }, 0, 0, false },
    { "cat", { "Cat and mouse", "猫鼠追逐", "El gato y el ratón", "Gato e rato", "Le chat et la souris", "Gatto e topo", "Katz und Maus", "Кошки-мышки" }, 0, 0, false },
};
const ListValue k_v138[] = {
    { "", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "2", { "2" }, 0, 0, false },
    { "4", { "4" }, 0, 0, false },
    { "6", { "6" }, 0, 0, false },
    { "8", { "8" }, 0, 0, false },
    { "10", { "10" }, 0, 0, false },
};
const ListValue k_v140[] = {
    { "0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "|1", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "3", { "3x" }, 0, 0, false },
    { "10", { "10x" }, 0, 0, false },
    { "30", { "30x" }, 0, 0, false },
};
const ListValue k_v141[] = {
    { "25", { "25 %" }, 0, 0, false },
    { "50", { "50 %" }, 0, 0, false },
    { "|100", { "100 %" }, 0, 0, false },
    { "200", { "200 %" }, 0, 0, false },
};
const ListValue k_v142[] = {
    { "0", { "Off", "关", "No", "Desligado", "Non", "No", "Aus", "Выкл." }, 0, 0, false },
    { "|1", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "2", { "More", "更多", "Más", "Mais", "Plus", "Di più", "Mehr", "Больше" }, 0, 0, false },
    { "3", { "Many", "很多", "Muchos", "Muitos", "Beaucoup", "Molti", "Viele", "Много" }, 0, 0, false },
};
const ListValue k_v143[] = {
    { "", { "Original", "原版", 0, 0, "D'origine", "Originale", 0, "Оригинал" }, 0, 0, false },
    { "bright", { "Bright", "明亮", "Claro", "Claro", "Clair", "Chiaro", "Hell", "Светлый" }, 0, 0, false },
    { "night", { "Night", "夜间", "Noche", "Noite", "Nuit", "Notte", "Nacht", "Ночной" }, 0, 0, false },
    { "classic", { "Classic", "经典", "Clásico", "Clássico", "Classique", "Classico", "Klassisch", "Классический" }, 0, 0, false },
};

const ListRow k_rows[] = {
    { "quality", "", P_GRAPHICS, -1, K_CHOICE, S_QUALITY, true, { "Quality", "画质", "Calidad", "Qualidade", "Qualité", "Qualità", "Qualität", "Качество" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v0, 4 },
    { "resolution", "LD_RES_TARGET", P_GRAPHICS, -1, K_CHOICE, S_RESOLUTIONS, false, { "Resolution", "分辨率", "Resolución", "Resolução", "Résolution", "Risoluzione", "Auflösung", "Разрешение" }, 0, 0, "", "", 0, 0, 0, 0, "p", 0, 0 },
    { "upscaling", "LD_AA", P_GRAPHICS, -1, K_CHOICE, S_LIST, false, { "Upscaling", "超分辨率", "Reescalado", 0, "Mise à l'échelle", 0, "Hochskalierung", "Апскейлинг" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v2, 15 },
    { "rate", "GT5_SPEED", P_GRAPHICS, -1, K_CHOICE, S_RATES, true, { "Frame rate", "帧率", "Imágenes por segundo", "Taxa de quadros", "Images par seconde", "Frequenza fotogrammi", "Bildrate", "Частота кадров" }, 0, 0, "", "", 0, 0, 0, 0, " fps", 0, 0 },
    { "framegen", "", P_GRAPHICS, -1, K_CHOICE, S_LIST, true, { "Frame generation", "帧生成", "Generación de imágenes", "Geração de quadros", "Génération d'images", "Generazione fotogrammi", "Bilderzeugung", "Генерация кадров" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v4, 7 },
    { "vsync", "LD_PRESENT_SYNC", P_GRAPHICS, -1, K_TOGGLE, S_LIST, true, { "V-sync", "垂直同步", "Sincronización vertical", "Sincronização vertical", "Synchro verticale", "Sincronia verticale", "V-Sync", "Вертикальная синхронизация" }, 0, 0, "|1|2|3|4", "0", 0, 0, 0, 0, 0, 0, 0 },
    { "window", "GT5_LAUNCH_WINDOW", P_GRAPHICS, -1, K_CHOICE, S_LIST, true, { "Window", "窗口", "Ventana", "Janela", "Fenêtre", "Finestra", "Fenster", "Окно" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v6, 3 },
    { "monitor", "PS3_MONITOR", P_GRAPHICS, -1, K_CHOICE, S_MONITORS, true, { "Monitor", "显示器", 0, 0, "Écran", 0, 0, "Монитор" }, "monitors2 windows", 0, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "fps", "GT5_OSD", P_GRAPHICS, -1, K_CHOICE, S_LIST, true, { "FPS counter", "帧率显示", "Contador de FPS", "Contador de FPS", "Compteur de FPS", "Contatore FPS", "FPS-Anzeige", "Счётчик FPS" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v8, 3 },
    { "controller", "PS3_WHEEL", P_CONTROLS, -1, K_CHOICE, S_CONTROLLERS, true, { "Controller", "手柄", "Mando", "Controle", "Manette", 0, 0, "Геймпад" }, 0, 0, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "triggers", "PAD_TRIGGERS", P_CONTROLS, -1, K_CHOICE, S_LIST, true, { "Triggers", "扳机键", "Gatillos", "Gatilhos", "Gâchettes", "Grilletti", "Trigger", "Триггеры" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v10, 2 },
    { "symbols", "GT5_BUTTON_SYMBOLS", P_CONTROLS, -1, K_CHOICE, S_LIST, true, { "Button symbols", "按键图标", "Símbolos de botones", "Símbolos dos botões", "Symboles des boutons", "Simboli dei tasti", "Tastensymbole", "Значки кнопок" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v11, 4 },
    { "vibration", "PAD_RUMBLE_STRENGTH", P_CONTROLS, -1, K_NUMBER, S_LIST, true, { "Vibration", "振动", "Vibración", "Vibração", 0, "Vibrazione", 0, "Вибрация" }, 0, 0, "", "", 0, 200, 10, 100, " %", 0, 0 },
    { "wheel", "", P_CONTROLS, -1, K_ACTION, S_LIST, true, { "Wheel", "方向盘", "Volante", "Volante", "Volant", "Volante", "Lenkrad", "Руль" }, "wheel !PS3_WHEEL=off|0|no", 0, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "wheelforce", "PS3_WHEEL_FFB", P_CONTROLS, -1, K_NUMBER, S_LIST, true, { "Wheel force", "方向盘力度", "Fuerza del volante", "Força do volante", "Force du volant", "Forza del volante", "Lenkradkraft", "Усилие на руле" }, "wheel !PS3_WHEEL=off|0|no", 0, "", "", 0, 100, 10, 100, " %", 0, 0 },
    { "keys", "", P_CONTROLS, -1, K_ACTION, S_LIST, true, { "Keyboard keys", "键盘按键", "Teclas", "Teclas", "Touches du clavier", "Tasti", "Tastenbelegung", "Назначение клавиш" }, 0, 0, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_mouse_steer", "PS3_MOUSE_STEER", P_CONTROLS, -1, K_TOGGLE, S_LIST, true, { "Mouse steering", "鼠标转向", "Dirección con ratón", "Direção com mouse", "Direction à la souris", "Sterzo con mouse", "Lenken mit der Maus", "Руление мышью" }, 0, 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_tilt_steer", "PS3_TILT_STEER", P_CONTROLS, -1, K_TOGGLE, S_LIST, true, { "Tilt steering", "体感转向", "Dirección por inclinación", "Direção por inclinação", "Direction par inclinaison", "Sterzo inclinando", "Lenken durch Neigen", "Руление наклоном" }, "sony", 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_volume", "GT5_VOLUME", P_GAME, -1, K_NUMBER, S_LIST, true, { "Volume", "音量", "Volumen", 0, 0, 0, "Lautstärke", "Громкость" }, 0, 0, "", "", 0, 100, 5, 100, " %", 0, 0 },
    { "music", "GT5_MUSIC", P_GAME, -1, K_TOGGLE, S_LIST, false, { "Music from a folder", "文件夹中的音乐", "Música de una carpeta", "Música de uma pasta", "Musique d'un dossier", "Musica da una cartella", "Musik aus einem Ordner", "Музыка из папки" }, 0, 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "fov", "PS3_OUTSIDE_FOV", P_GAME, -1, K_CHOICE, S_LIST, true, { "Field of view", "视野", "Campo de visión", "Campo de visão", "Champ de vision", "Campo visivo", "Sichtfeld", "Угол обзора" }, 0, [] { return (bool)(gt5_outside_fov_found()); }, "", "", 0, 0, 0, 0, "°", k_v20, 10 },
    { "ps3_chase_dist", "PS3_CHASE_DIST", P_GAME, -1, K_CHOICE, S_LIST, true, { "Chase camera distance", "追尾视角距离", "Distancia de cámara trasera", "Distância da câmera traseira", "Distance caméra arrière", "Distanza visuale esterna", "Abstand der Verfolgerkamera", "Дальность камеры сзади" }, 0, [] { return (bool)(gt5_chasecam_found()); }, "", "", 0, 0, 0, 0, " %", k_v21, 10 },
    { "hud", "GT5_HUD_THEME", P_GAME, -1, K_CHOICE, S_HUD, true, { "HUD" }, 0, [] { return (bool)(gt5_hud_found()); }, "", "", 0, 0, 0, 0, 0, k_v22, 5 },
    { "movie", "PS3_SKIP_INTRO", P_GAME, -1, K_CHOICE, S_LIST, false, { "Opening movie", "开场影片", "Vídeo de introducción", "Vídeo de abertura", "Vidéo d'introduction", "Filmato iniziale", "Vorspannfilm", "Вступительный ролик" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v23, 3 },
    { "units", "", P_GAME, -1, K_CHOICE, S_LIST, true, { "Units", "单位", "Unidades", "Unidades", "Unités", "Unità", "Einheiten", "Единицы измерения" }, 0, [] { return (bool)(gt5_units_found()); }, "", "", 0, 0, 0, 0, 0, k_v24, 7 },
    { "language", "PS3_LANG", P_GAME, -1, K_CHOICE, S_LANGUAGES, false, { "Language", "语言", "Idioma", "Idioma", "Langue", "Lingua", "Sprache", "Язык" }, 0, 0, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "antialiasing", "LD_AA", P_ALL, 0, K_CHOICE, S_LIST, false, { "Anti-aliasing", "抗锯齿", "Antialiasing", "Antisserrilhado", "Anticrénelage", "Antialiasing", "Kantenglättung", "Сглаживание" }, "smaa LD_AA=|smaa|off|0|fxaa|msaa4", 0, "", "", 0, 0, 0, 0, 0, k_v26, 2 },
    { "ld_aniso", "LD_ANISO", P_ALL, 0, K_CHOICE, S_LIST, true, { "Anisotropic filtering", "各向异性过滤", "Filtro anisotrópico", "Filtro anisotrópico", "Filtrage anisotrope", "Filtro anisotropico", "Anisotrope Filterung", "Анизотропная фильтрация" }, 0, 0, "", "", 0, 0, 0, 0, "x", k_v27, 5 },
    { "ld_tex_detail", "LD_TEX_DETAIL", P_ALL, 0, K_CHOICE, S_LIST, false, { "Textures", "贴图", "Texturas", "Texturas", 0, "Texture", "Texturen", "Качество текстур" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v28, 4 },
    { "ld_hdr", "LD_HDR", P_ALL, 0, K_TOGGLE, S_LIST, false, { "HDR" }, "hdr dx12", 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ld_hdr_paper", "LD_HDR_PAPER", P_ALL, 0, K_NUMBER, S_LIST, true, { "HDR brightness", "HDR 亮度", "Brillo HDR", "Brilho do HDR", "Luminosité HDR", "Luminosità HDR", "HDR-Helligkeit", "Яркость HDR" }, "hdr dx12 LD_HDR=1", 0, "", "", 80, 500, 10, 200, " nits", 0, 0 },
    { "look", "GT5_LOOK", P_ALL, 0, K_CHOICE, S_LOOKS, true, { "Look", "色彩风格", "Estilo", "Estilo", "Style", "Stile", "Farbstil", "Цветовой стиль" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v31, 15 },
    { "gt5_look_bright", "GT5_LOOK_BRIGHT", P_ALL, 0, K_NUMBER, S_LIST, true, { "Brightness", "亮度", "Brillo", "Brilho", "Luminosité", "Luminosità", "Helligkeit", "Яркость" }, 0, 0, "", "", -20, 20, 1, 0, 0, 0, 0 },
    { "gt5_look_contrast", "GT5_LOOK_CONTRAST", P_ALL, 0, K_NUMBER, S_LIST, true, { "Contrast", "对比度", "Contraste", "Contraste", "Contraste", "Contrasto", "Kontrast", "Контраст" }, 0, 0, "", "", 50, 150, 2, 100, " %", 0, 0 },
    { "gt5_look_colour", "GT5_LOOK_COLOUR", P_ALL, 0, K_NUMBER, S_LIST, true, { "Saturation", "饱和度", "Saturación", "Saturação", 0, "Saturazione", "Sättigung", "Насыщенность" }, 0, 0, "", "", 0, 200, 5, 100, " %", 0, 0 },
    { "gt5_look_warm", "GT5_LOOK_WARM", P_ALL, 0, K_NUMBER, S_LIST, true, { "Warmth", "色温", "Calidez", "Temperatura de cor", "Chaleur", "Calore", "Farbwärme", "Теплота цвета" }, 0, 0, "", "", -20, 20, 1, 0, 0, 0, 0 },
    { "gt5_look_sharpen", "GT5_LOOK_SHARPEN", P_ALL, 0, K_CHOICE, S_LIST, true, { "Sharpness", "锐度", "Nitidez", "Nitidez", "Netteté", "Nitidezza", "Schärfe", "Резкость" }, 0, 0, "", "", 0, 0, 0, 0, " %", k_v36, 4 },
    { "ps3_sun_glare", "PS3_SUN_GLARE", P_ALL, 0, K_CHOICE, S_LIST, true, { "Sun glare", "阳光眩光", "Deslumbramiento del sol", "Brilho do sol", "Éblouissement du soleil", "Bagliore del sole", "Sonnenblendung", "Блики солнца" }, 0, [] { return (bool)(gt5_sunglare_found()); }, "", "", 0, 0, 0, 0, " %", k_v37, 5 },
    { "ld_shadows", "LD_SHADOWS", P_ALL, 1, K_CHOICE, S_LIST, true, { "Shadows", "阴影", "Sombras", "Sombras", "Ombres", "Ombre", "Schatten", "Тени" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v38, 3 },
    { "ps3_car_no_shadow", "PS3_CAR_NO_SHADOW", P_ALL, 1, K_TOGGLE, S_LIST, true, { "Car shadows", "车辆阴影", "Sombras de coches", "Sombras dos carros", "Ombres des voitures", "Ombre delle auto", "Autoschatten", "Тени машин" }, 0, [] { return (bool)((gt5_car_passes_found() & 1) != 0); }, "", "1", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_track_shadows", "PS3_TRACK_SHADOWS", P_ALL, 1, K_TOGGLE, S_LIST, true, { "Scenery shadows", "场景阴影", "Sombras del entorno", "Sombras do cenário", "Ombres du décor", "Ombre dello scenario", "Umgebungsschatten", "Тени окружения" }, 0, [] { return (bool)((gt5_envshadow_found() & 16) != 0); }, "1", "0", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_light_shadows", "PS3_LIGHT_SHADOWS", P_ALL, 1, K_TOGGLE, S_LIST, true, { "Headlight shadows", "车灯阴影", "Sombras de los faros", "Sombras dos faróis", "Ombres des phares", "Ombre dei fari", "Scheinwerferschatten", "Тени от фар" }, 0, [] { return (bool)((gt5_world_shadow_found() & 2) != 0); }, "|1|2", "0", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_car_detail", "PS3_CAR_DETAIL", P_ALL, 2, K_CHOICE, S_LIST, true, { "Car detail", "车辆细节", "Detalle de coches", "Detalhe dos carros", "Détail des voitures", "Dettaglio auto", "Autodetails", "Детализация машин" }, 0, [] { return (bool)(gt5_car_detail_found()); }, "", "", 0, 0, 0, 0, " %", k_v42, 8 },
    { "ld_reflections", "LD_REFLECTIONS", P_ALL, 2, K_CHOICE, S_LIST, true, { "Car reflections", "车身反射", "Reflejos en coches", "Reflexos nos carros", "Reflets des voitures", "Riflessi sulle auto", "Autospiegelungen", "Качество отражений" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v43, 4 },
    { "ps3_no_mirror", "PS3_NO_MIRROR", P_ALL, 2, K_TOGGLE, S_LIST, true, { "Mirror", "后视镜", "Retrovisor", "Retrovisor", "Rétroviseur", "Specchietto", "Rückspiegel", "Зеркало заднего вида" }, 0, [] { return (bool)(gt5_mirror_found()); }, "", "1", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_no_window_fx", "PS3_NO_WINDOW_FX", P_ALL, 2, K_TOGGLE, S_LIST, true, { "Rain and dirt on glass", "车窗雨滴和污渍", "Lluvia y suciedad en el cristal", "Chuva e sujeira no vidro", "Pluie et saleté sur la vitre", "Pioggia e sporco sul vetro", "Regen und Schmutz auf Glas", "Дождь и грязь на стекле" }, 0, [] { return (bool)((gt5_skip_found() & 2) != 0); }, "", "1", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_std_cockpit", "GT5_STD_COCKPIT", P_ALL, 2, K_TOGGLE, S_LIST, false, { "Standard car cockpits", "标准车驾驶舱", "Interiores de coches estándar", "Cockpits dos carros padrão", "Cockpits des voitures standard", "Abitacoli delle auto standard", "Cockpits der Standardautos", "Кокпиты стандартных машин" }, 0, [] { return (bool)(gt5_stdcockpit_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_headlights", "PS3_HEADLIGHTS", P_ALL, 2, K_CHOICE, S_LIST, true, { "Headlights", "车灯", "Faros", "Faróis", "Phares", "Fari", "Scheinwerfer", "Фары" }, 0, [] { return (bool)(gt5_headlamps_found()); }, "", "", 0, 0, 0, 0, 0, k_v47, 3 },
    { "ps3_headlight_power", "PS3_HEADLIGHT_POWER", P_ALL, 2, K_CHOICE, S_LIST, true, { "Headlight strength", "车灯亮度", "Potencia de los faros", "Potência dos faróis", "Puissance des phares", "Potenza dei fari", "Stärke der Scheinwerfer", "Яркость фар" }, 0, [] { return (bool)(gt5_headlamps_power_found()); }, "", "", 0, 0, 0, 0, 0, k_v48, 4 },
    { "ps3_world_detail", "PS3_WORLD_DETAIL", P_ALL, 3, K_CHOICE, S_LIST, true, { "Track detail", "赛道细节", "Detalle del circuito", "Detalhe da pista", "Détail du circuit", "Dettaglio pista", "Streckendetails", "Детализация трассы" }, 0, [] { return (bool)(gt5_world_detail_found()); }, "", "", 0, 0, 0, 0, " %", k_v49, 8 },
    { "gt5_heavy_tracks", "GT5_HEAVY_TRACKS", P_ALL, 3, K_CHOICE, S_LIST, true, { "Less detail in cities", "城市赛道降低细节", "Menos detalle en ciudades", "Menos detalhe nas cidades", "Moins de détails en ville", "Meno dettagli nelle città", "Weniger Details in Städten", "Меньше деталей в городах" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v50, 4 },
    { "ps3_draw_dist", "PS3_DRAW_DIST", P_ALL, 3, K_CHOICE, S_LIST, true, { "View distance", "可视距离", "Distancia de visión", "Distância de visão", "Distance de vue", "Distanza visiva", "Sichtweite", "Дальность прорисовки" }, 0, [] { return (bool)(gt5_world_detail_found()); }, "", "", 0, 0, 0, 0, " %", k_v51, 4 },
    { "ps3_no_crowd", "PS3_NO_CROWD", P_ALL, 3, K_TOGGLE, S_LIST, true, { "Spectators", "观众", "Espectadores", "Espectadores", "Spectateurs", "Spettatori", "Zuschauer", "Зрители" }, 0, [] { return (bool)((gt5_skip_found() & 1) != 0); }, "", "1", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_race_cars", "PS3_RACE_CARS", P_ALL, 4, K_CHOICE, S_LIST, true, { "Cars in a race", "比赛车辆数", "Coches por carrera", "Carros por corrida", "Voitures par course", "Auto in gara", "Autos im Rennen", "Машин в заезде" }, 0, [] { return (bool)(gt5_car_detail_found()); }, "", "", 0, 0, 0, 0, 0, k_v53, 5 },
    { "gt5_race_laps", "GT5_RACE_LAPS", P_ALL, 4, K_CHOICE, S_LIST, true, { "Laps in a race", "比赛圈数", "Vueltas por carrera", "Voltas por corrida", "Tours par course", "Giri per gara", "Runden im Rennen", "Кругов в заезде" }, 0, [] { return (bool)(gt5_endurance_found()); }, "", "", 0, 0, 0, 0, 0, k_v54, 6 },
    { "gt5_endurance", "GT5_ENDURANCE", P_ALL, 4, K_CHOICE, S_LIST, true, { "Endurance length", "耐力赛时长", "Duración de resistencia", "Duração das de resistência", "Durée des courses d'endurance", "Durata gare endurance", "Dauer der Langstrecken", "Гонки на выносливость" }, 0, [] { return (bool)(gt5_endurance_found()); }, "", "", 0, 0, 0, 0, " min", k_v55, 5 },
    { "gt5_autopilot", "GT5_AUTOPILOT", P_ALL, 4, K_TOGGLE, S_LIST, true, { "Autopilot", "自动驾驶", "Piloto automático", "Piloto automático", "Pilote automatique", "Pilota automatico", 0, "Автопилот" }, 0, [] { return (bool)(gt5_autopilot_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "grip", "", P_ALL, 4, K_CHOICE, S_LIST, false, { "Tyre grip", "轮胎抓地力", "Agarre de neumáticos", "Aderência dos pneus", "Adhérence des pneus", "Aderenza gomme", "Reifenhaftung", "Сцепление шин" }, 0, 0, "", "", 0, 0, 0, 0, " %", k_v57, 12 },
    { "gt5_hud_meter", "GT5_HUD_METER", P_ALL, 5, K_CHOICE, S_LIST, true, { "Speedometer", "车速表", "Velocímetro", "Velocímetro", "Compteur de vitesse", "Tachimetro", "Tacho", "Спидометр" }, "!GT5_HUD_THEME=photo", [] { return (bool)((gt5_hud_found() & 1) != 0); }, "", "", 0, 0, 0, 0, 0, k_v58, 3 },
    { "gt5_hud_wide", "GT5_HUD_WIDE", P_ALL, 5, K_CHOICE, S_LIST, true, { "HUD width", "HUD 宽度", "Ancho del HUD", "Largura do HUD", "Largeur du HUD", "Larghezza HUD", "HUD-Breite", "Ширина HUD" }, "wide !GT5_HUD_THEME=photo", [] { return (bool)((gt5_hud_found() & 2) != 0 && ps3_display_wide() > 0); }, "", "", 0, 0, 0, 0, 0, k_v59, 3 },
    { "gt5_menu_fill", "GT5_MENU_FILL", P_ALL, 5, K_CHOICE, S_LIST, true, { "Menu width", "菜单宽度", "Ancho de los menús", "Largura dos menus", "Largeur des menus", "Larghezza menu", "Menübreite", "Ширина меню" }, "wide", [] { return (bool)(gt5_menufill_found() != 0 && ps3_display_wide() > 0); }, "", "", 0, 0, 0, 0, 0, k_v60, 2 },
    { "hudedit", "", P_ALL, 5, K_ACTION, S_LIST, true, { "Move HUD parts", "移动 HUD 部件", "Mover partes del HUD", "Mover partes do HUD", "Déplacer le HUD", "Sposta parti HUD", "HUD anordnen", "Расположение HUD" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_hud_found()); }, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_hud_inputs", "GT5_HUD_INPUTS", P_ALL, 5, K_TOGGLE, S_LIST, true, { "Pedals and steering", "踏板和转向", "Pedales y dirección", "Pedais e direção", "Pédales et direction", "Pedali e sterzo", "Pedale und Lenkung", "Педали и руль" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_telemetry_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_hud_delta", "GT5_HUD_DELTA", P_ALL, 5, K_TOGGLE, S_LIST, true, { "Lap time difference", "单圈时间差", "Diferencia por vuelta", "Diferença por volta", "Écart au tour", "Distacco sul giro", "Rundenzeitdifferenz", "Разница времени круга" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_telemetry_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_hud_sectors", "GT5_HUD_SECTORS", P_ALL, 5, K_TOGGLE, S_LIST, true, { "Sector times", "分段时间", "Tiempos por sector", "Tempos por setor", "Temps par secteur", "Tempi per settore", "Sektorzeiten", "Время по секторам" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_telemetry_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_hud_fuel", "GT5_HUD_FUEL", P_ALL, 5, K_TOGGLE, S_LIST, true, { "Fuel per lap", "每圈油耗", "Combustible por vuelta", "Combustível por volta", "Carburant par tour", "Carburante per giro", "Verbrauch pro Runde", "Расход топлива на круг" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_telemetry_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_hud_overtake", "GT5_HUD_OVERTAKE", P_ALL, 5, K_TOGGLE, S_LIST, true, { "Names of overtaken cars", "被超车辆的名称", "Nombre de coches adelantados", "Nomes dos carros ultrapassados", "Noms des voitures doublées", "Nomi delle auto superate", "Namen überholter Autos", "Названия обогнанных машин" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_passcard_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_hud_names", "GT5_HUD_NAMES", P_ALL, 5, K_CHOICE, S_LIST, true, { "Names in the running order", "车手排名中的名称", "Nombres en la clasificación", "Nomes na classificação", "Noms dans le classement", "Nomi in classifica", "Namen in der Rangliste", "Имена в списке позиций" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_passcard_rows_found()); }, "", "", 0, 0, 0, 0, 0, k_v67, 2 },
    { "gt5_hud_drift", "GT5_HUD_DRIFT", P_ALL, 5, K_TOGGLE, S_LIST, true, { "Drift score", "漂移得分", "Puntos de derrape", "Pontos de drift", "Score de drift", "Punteggio drift", "Driftpunkte", "Очки дрифта" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_telemetry_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "radar", "GT5_HUD_RADAR", P_ALL, 5, K_CHOICE, S_LIST, true, { "Radar", "雷达", 0, 0, 0, 0, 0, "Радар" }, "!GT5_HUD_THEME=photo", [] { return (bool)(gt5_radar_found()); }, "", "", 0, 0, 0, 0, 0, k_v69, 3 },
    { "gt5_hud_radar_style", "GT5_HUD_RADAR_STYLE", P_ALL, 5, K_CHOICE, S_LIST, true, { "Radar look", "雷达样式", "Aspecto del radar", "Visual do radar", "Aspect du radar", "Aspetto radar", "Radar-Aussehen", "Вид радара" }, "!GT5_HUD_RADAR= !GT5_HUD_THEME=photo", [] { return (bool)(gt5_radar_found()); }, "", "", 0, 0, 0, 0, 0, k_v70, 3 },
    { "gt5_hud_radar_pos", "GT5_HUD_RADAR_POS", P_ALL, 5, K_CHOICE, S_LIST, true, { "Radar position", "雷达位置", "Posición del radar", "Posição do radar", "Position du radar", "Posizione radar", "Radarposition", "Положение радара" }, "!GT5_HUD_RADAR= !GT5_HUD_THEME=photo", [] { return (bool)(gt5_radar_found()); }, "", "", 0, 0, 0, 0, 0, k_v71, 5 },
    { "gt5_hud_radar_size", "GT5_HUD_RADAR_SIZE", P_ALL, 5, K_CHOICE, S_LIST, true, { "Radar size", "雷达大小", "Tamaño del radar", "Tamanho do radar", "Taille du radar", "Dimensione radar", "Radargröße", "Размер радара" }, "!GT5_HUD_RADAR= !GT5_HUD_THEME=photo", [] { return (bool)(gt5_radar_found()); }, "", "", 0, 0, 0, 0, " %", k_v72, 5 },
    { "gt5_hud_radar_range", "GT5_HUD_RADAR_RANGE", P_ALL, 5, K_CHOICE, S_LIST, true, { "Radar range", "雷达范围", "Alcance del radar", "Alcance do radar", "Portée du radar", "Raggio del radar", "Radarreichweite", "Дальность радара" }, "!GT5_HUD_RADAR= !GT5_HUD_THEME=photo", [] { return (bool)(gt5_radar_found()); }, "", "", 0, 0, 0, 0, " m", k_v73, 6 },
    { "ps3_cockpit_fov", "PS3_COCKPIT_FOV", P_ALL, 6, K_CHOICE, S_LIST, true, { "Cockpit field of view", "车内视野", "Campo de visión interior", "Campo de visão interno", "Champ de vision cockpit", "Campo visivo abitacolo", "Sichtfeld im Cockpit", "Угол обзора в кокпите" }, 0, 0, "", "", 0, 0, 0, 0, "°", k_v74, 10 },
    { "ps3_cockpit_seat", "PS3_COCKPIT_SEAT", P_ALL, 6, K_CHOICE, S_LIST, true, { "Seat position", "座椅前后", "Posición del asiento", "Posição do banco", "Position du siège", "Posizione sedile", "Sitzposition", "Положение сиденья" }, 0, 0, "", "", 0, 0, 0, 0, " cm", k_v75, 9 },
    { "ps3_cockpit_height", "PS3_COCKPIT_HEIGHT", P_ALL, 6, K_CHOICE, S_LIST, true, { "Seat height", "座椅高度", "Altura del asiento", "Altura do banco", "Hauteur du siège", "Altezza sedile", "Sitzhöhe", "Высота сиденья" }, 0, 0, "", "", 0, 0, 0, 0, " cm", k_v76, 5 },
    { "ps3_cockpit_head", "PS3_COCKPIT_HEAD", P_ALL, 6, K_CHOICE, S_LIST, true, { "Head movement", "头部晃动", "Movimiento de cabeza", "Movimento da cabeça", "Mouvement de la tête", "Movimento della testa", "Kopfbewegung", "Движение головы" }, 0, [] { return (bool)(gt5_cockpit_steady_found()); }, "", "", 0, 0, 0, 0, " %", k_v77, 5 },
    { "ps3_cockpit_level", "PS3_COCKPIT_LEVEL", P_ALL, 6, K_TOGGLE, S_LIST, true, { "Level horizon", "保持地平线水平", "Horizonte nivelado", "Horizonte nivelado", "Horizon stable", "Orizzonte livellato", "Gerader Horizont", "Ровный горизонт" }, 0, [] { return (bool)(gt5_cockpit_steady_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_cockpit_steady", "PS3_COCKPIT_STEADY", P_ALL, 6, K_CHOICE, S_LIST, true, { "Steady view", "稳定视角", "Vista estable", "Visão estável", "Vue stabilisée", "Visuale stabile", "Ruhige Sicht", "Стабильный обзор" }, 0, [] { return (bool)(gt5_cockpit_steady_found()); }, "", "", 0, 0, 0, 0, 0, k_v79, 4 },
    { "ps3_cockpit_look", "PS3_COCKPIT_LOOK", P_ALL, 6, K_CHOICE, S_LIST, true, { "Look into turns", "看向弯道", "Mirar hacia la curva", "Olhar para a curva", "Regard dans les virages", "Sguardo in curva", "Blick in die Kurve", "Взгляд в поворот" }, 0, [] { return (bool)(gt5_cockpit_steady_found()); }, "", "", 0, 0, 0, 0, "°", k_v80, 6 },
    { "ps3_chase_height", "PS3_CHASE_HEIGHT", P_ALL, 6, K_CHOICE, S_LIST, true, { "Chase camera height", "追尾视角高度", "Altura de cámara trasera", "Altura da câmera traseira", "Hauteur caméra arrière", "Altezza visuale esterna", "Höhe der Verfolgerkamera", "Высота камеры сзади" }, 0, [] { return (bool)(gt5_chasecam_found()); }, "", "", 0, 0, 0, 0, " %", k_v81, 10 },
    { "ps3_chase_move", "PS3_CHASE_MOVE", P_ALL, 6, K_CHOICE, S_LIST, true, { "Chase camera movement", "追尾视角跟随", "Movimiento de cámara trasera", "Movimento da câmera traseira", "Mouvement caméra arrière", "Movimento visuale esterna", "Bewegung der Verfolgerkamera", "Движение камеры сзади" }, 0, [] { return (bool)(gt5_chaseswing_found()); }, "", "", 0, 0, 0, 0, 0, k_v82, 3 },
    { "gt5_orbit_cam", "GT5_ORBIT_CAM", P_ALL, 6, K_TOGGLE, S_LIST, true, { "Right stick looks around", "右摇杆环顾", "Mirar con stick derecho", "Olhar com direcional direito", "Regarder au stick droit", "Guarda con levetta destra", "Umsehen mit rechtem Stick", "Обзор правым стиком" }, 0, [] { return (bool)(gt5_orbit_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_headtrack", "PS3_HEADTRACK", P_ALL, 6, K_CHOICE, S_LIST, true, { "Head tracking", "头部追踪", "Seguimiento de cabeza", "Rastreio de cabeça", "Suivi de la tête", "Tracciamento testa", "Kopfverfolgung", "Отслеживание головы" }, 0, [] { return (bool)(gt5_cockpit_steady_found()); }, "", "", 0, 0, 0, 0, 0, k_v84, 3 },
    { "gt5_freecam", "GT5_FREECAM", P_ALL, 6, K_TOGGLE, S_LIST, true, { "Free camera", "自由视角", "Cámara libre", "Câmera livre", "Caméra libre", "Visuale libera", "Freie Kamera", "Свободная камера" }, 0, [] { return (bool)(gt5_freecam_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_photo_aperture", "GT5_PHOTO_APERTURE", P_ALL, 6, K_CHOICE, S_LIST, true, { "Photo aperture", "照片光圈", "Apertura de foto", "Abertura da foto", "Ouverture photo", "Apertura foto", "Fotoblende", "Диафрагма фото" }, "dx12 GT5_FREECAM=1", [] { return (bool)(gt5_freecam_found()); }, "", "", 0, 0, 0, 0, 0, k_v86, 9 },
    { "gt5_photo_crop", "GT5_PHOTO_CROP", P_ALL, 6, K_CHOICE, S_LIST, true, { "Photo shape", "照片比例", "Formato de foto", "Formato da foto", "Format photo", "Formato foto", "Fotoformat", "Формат фото" }, "dx12 GT5_FREECAM=1", [] { return (bool)(gt5_freecam_found()); }, "", "", 0, 0, 0, 0, 0, k_v87, 7 },
    { "gt5_photo_border", "GT5_PHOTO_BORDER", P_ALL, 6, K_CHOICE, S_LIST, true, { "Photo border", "照片边框", "Borde de foto", "Borda da foto", "Bordure photo", "Bordo foto", "Fotorahmen", "Рамка фото" }, "dx12 GT5_FREECAM=1", [] { return (bool)(gt5_freecam_found()); }, "", "", 0, 0, 0, 0, 0, k_v88, 4 },
    { "ps3_audio_channels", "PS3_AUDIO_CHANNELS", P_ALL, 7, K_CHOICE, S_LIST, false, { "Speakers", "扬声器", "Altavoces", "Alto-falantes", "Haut-parleurs", "Altoparlanti", "Lautsprecher", "Колонки" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v89, 3 },
    { "gt5_mute_background", "GT5_MUTE_BACKGROUND", P_ALL, 7, K_TOGGLE, S_LIST, true, { "Sound in the background", "后台声音", "Sonido en segundo plano", "Som em segundo plano", "Son en arrière-plan", "Audio in background", "Ton im Hintergrund", "Звук в фоне" }, 0, 0, "|0", "1", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_revs", "GT5_REVS", P_ALL, 7, K_TOGGLE, S_LIST, true, { "Engines in menus", "菜单中的引擎", "Motores en los menús", "Motores nos menus", "Moteurs dans les menus", "Motori nei menu", "Motoren in Menüs", "Двигатели в меню" }, 0, [] { return (bool)(gt5_showcar_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_revs_volume", "GT5_REVS_VOLUME", P_ALL, 7, K_NUMBER, S_LIST, true, { "Engine volume in menus", "菜单引擎音量", "Volumen de los motores en menús", "Volume dos motores nos menus", "Volume des moteurs (menus)", "Volume motori nei menu", "Motorlautstärke in Menüs", "Громкость двигателей в меню" }, "GT5_REVS=1", [] { return (bool)(gt5_showcar_found()); }, "", "", 0, 100, 5, 70, " %", 0, 0 },
    { "gt5_revs_lights", "GT5_REVS_LIGHTS", P_ALL, 7, K_TOGGLE, S_LIST, true, { "Headlights in menus", "菜单中的车灯", "Faros en los menús", "Faróis nos menus", "Phares dans les menus", "Fari nei menu", "Scheinwerfer in Menüs", "Фары в меню" }, "GT5_REVS=1", [] { return (bool)(gt5_showcar_found()); }, "|1|high", "0", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_music_shuffle", "GT5_MUSIC_SHUFFLE", P_ALL, 7, K_TOGGLE, S_LIST, false, { "Shuffle music", "随机播放音乐", "Música aleatoria", "Música aleatória", "Musique aléatoire", "Musica casuale", "Zufällige Musik", "Перемешивать музыку" }, "GT5_MUSIC=1", 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_music_nonstop", "GT5_MUSIC_NONSTOP", P_ALL, 7, K_CHOICE, S_LIST, false, { "Your music plays", "你的音乐播放于", "Tu música suena", "Sua música toca", "Votre musique joue", "La tua musica suona", "Deine Musik läuft", "Ваша музыка играет" }, "GT5_MUSIC=1", 0, "", "", 0, 0, 0, 0, 0, k_v95, 2 },
    { "gt5_music_nonstop_volume", "GT5_MUSIC_NONSTOP_VOLUME", P_ALL, 7, K_NUMBER, S_LIST, true, { "Your music's volume", "你的音乐音量", "Volumen de tu música", "Volume da sua música", "Volume de votre musique", "Volume della tua musica", "Lautstärke deiner Musik", "Громкость вашей музыки" }, "GT5_MUSIC=1 !GT5_MUSIC_NONSTOP=0", 0, "", "", 0, 100, 5, 70, " %", 0, 0 },
    { "gt5_song_card", "GT5_SONG_CARD", P_ALL, 7, K_CHOICE, S_LIST, true, { "Song card", "歌曲卡片", "Tarjeta de canción", "Cartão da música", "Carte du morceau", "Scheda del brano", "Titelanzeige", "Карточка песни" }, "GT5_MUSIC=1", 0, "", "", 0, 0, 0, 0, 0, k_v97, 3 },
    { "gt5_spotter", "GT5_SPOTTER", P_ALL, 7, K_CHOICE, S_LIST, true, { "Spotter", "语音提示", "Observador", "Observador", 0, 0, 0, "Споттер" }, 0, [] { return (bool)(gt5_radar_found()); }, "", "", 0, 0, 0, 0, 0, k_v98, 4 },
    { "gt5_spotter_volume", "GT5_SPOTTER_VOLUME", P_ALL, 7, K_NUMBER, S_LIST, true, { "Voice volume", "语音音量", "Volumen de la voz", "Volume da voz", "Volume de la voix", "Volume della voce", "Lautstärke der Stimme", "Громкость голоса" }, "GT5_SPOTTER=beep|voice+GT5_ENGINEER_VOICE=voice|both", [] { return (bool)(gt5_radar_found()); }, "", "", 0, 100, 5, 40, " %", 0, 0 },
    { "ps3_wheel_range", "PS3_WHEEL_RANGE", P_ALL, 8, K_CHOICE, S_LIST, true, { "Wheel rotation", "方向盘转角", "Giro del volante", "Giro do volante", "Rotation du volant", "Rotazione volante", "Lenkradwinkel", "Угол поворота руля" }, "wheel !PS3_WHEEL=off|0|no", 0, "", "", 0, 0, 0, 0, "°", k_v100, 5 },
    { "ps3_wheel_ffb_invert", "PS3_WHEEL_FFB_INVERT", P_ALL, 8, K_TOGGLE, S_LIST, true, { "Reverse wheel force", "反转方向盘力", "Invertir fuerza del volante", "Inverter força do volante", "Inverser la force du volant", "Inverti forza volante", "Lenkradkraft umkehren", "Инверсия усилия на руле" }, "wheel !PS3_WHEEL=off|0|no", 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_wheel_pedal_deadzone", "PS3_WHEEL_PEDAL_DEADZONE", P_ALL, 8, K_NUMBER, S_LIST, true, { "Pedal dead zone", "踏板死区", "Zona muerta de pedales", "Zona morta dos pedais", "Zone morte des pédales", "Zona morta pedali", "Pedal-Totzone", "Мёртвая зона педалей" }, "wheel !PS3_WHEEL=off|0|no", 0, "", "", 0, 30, 1, 2, " %", 0, 0 },
    { "ps3_wheel_model", "PS3_WHEEL_MODEL", P_ALL, 8, K_CHOICE, S_LIST, true, { "Wheel type", "方向盘型号", "Tipo de volante", "Tipo de volante", "Type de volant", "Tipo di volante", "Lenkradtyp", "Тип руля" }, "wheel !PS3_WHEEL=off|0|no", 0, "", "", 0, 0, 0, 0, 0, k_v103, 2 },
    { "gt5_vibration_steady", "GT5_VIBRATION_STEADY", P_ALL, 9, K_CHOICE, S_LIST, true, { "Long vibration", "长时间振动", "Vibración prolongada", "Vibração prolongada", "Vibration prolongée", "Vibrazione prolungata", "Lange Vibration", "Долгая вибрация" }, 0, [] { return (bool)(gt5_vibration_found()); }, "", "", 0, 0, 0, 0, 0, k_v104, 2 },
    { "ps3_pad_steer", "PS3_PAD_STEER", P_ALL, 9, K_TOGGLE, S_LIST, true, { "Direct stick steering", "摇杆直接转向", "Dirección directa del stick", "Direção direta no analógico", "Direction directe au stick", "Sterzo diretto levetta", "Direkte Stick-Lenkung", "Прямое руление стиком" }, 0, 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_pad_steer_lock", "PS3_PAD_STEER_LOCK", P_ALL, 9, K_NUMBER, S_LIST, true, { "Stick steering lock", "摇杆转向幅度", "Giro máximo del stick", "Giro máximo do analógico", "Braquage max du stick", "Sterzata massima levetta", "Lenkeinschlag am Stick", "Предел руления стиком" }, "PS3_PAD_STEER=1", 0, "", "", 10, 100, 5, 100, " %", 0, 0 },
    { "ps3_keys_steer", "PS3_KEYS_STEER", P_ALL, 9, K_TOGGLE, S_LIST, true, { "Direct keyboard steering", "键盘直接转向", "Dirección directa del teclado", "Direção direta no teclado", "Direction directe au clavier", "Sterzo diretto da tastiera", "Direkte Tastaturlenkung", "Прямое руление с клавиатуры" }, 0, 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_keys_steer_sens", "PS3_KEYS_STEER_SENS", P_ALL, 9, K_CHOICE, S_LIST, true, { "Keyboard sensitivity", "键盘灵敏度", "Sensibilidad del teclado", "Sensibilidade do teclado", "Sensibilité du clavier", "Sensibilità della tastiera", "Tastaturempfindlichkeit", "Чувствительность клавиатуры" }, "PS3_KEYS_STEER=1", 0, "", "", 0, 0, 0, 0, 0, k_v108, 3 },
    { "pad_ds_triggers", "PAD_DS_TRIGGERS", P_ALL, 9, K_CHOICE, S_LIST, true, { "Trigger resistance", "扳机阻力", "Resistencia de gatillos", "Resistência dos gatilhos", "Résistance des gâchettes", "Resistenza grilletti", "Triggerwiderstand", "Сопротивление триггеров" }, "sony", 0, "", "", 0, 0, 0, 0, 0, k_v109, 3 },
    { "pad_xb_triggers", "PAD_XB_TRIGGERS", P_ALL, 9, K_TOGGLE, S_LIST, true, { "Trigger vibration", "扳机振动", "Vibración de gatillos", "Vibração dos gatilhos", "Vibration des gâchettes", "Vibrazione grilletti", "Trigger-Vibration", "Вибрация триггеров" }, "xbox windows", 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "pad_ds_haptics", "PAD_DS_HAPTICS", P_ALL, 9, K_TOGGLE, S_LIST, true, { "Detailed vibration", "细腻振动", "Vibración detallada", "Vibração detalhada", "Vibration détaillée", "Vibrazione dettagliata", "Detaillierte Vibration", "Подробная вибрация" }, 0, 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "ps3_tilt_steer_angle", "PS3_TILT_STEER_ANGLE", P_ALL, 9, K_NUMBER, S_LIST, true, { "Tilt for full lock", "满舵倾斜角度", "Inclinación máxima", "Inclinação máxima", "Inclinaison maximale", "Inclinazione massima", "Neigung für Vollausschlag", "Наклон для полного поворота" }, "sony PS3_TILT_STEER=1", 0, "", "", 10, 120, 5, 40, "°", 0, 0 },
    { "ps3_mouse_steer_sens", "PS3_MOUSE_STEER_SENS", P_ALL, 9, K_NUMBER, S_LIST, true, { "Mouse sensitivity", "鼠标灵敏度", "Sensibilidad del ratón", "Sensibilidade do mouse", "Sensibilité de la souris", "Sensibilità mouse", "Mausempfindlichkeit", "Чувствительность мыши" }, "PS3_MOUSE_STEER=1", 0, "", "", 5, 1000, 5, 100, " %", 0, 0 },
    { "ps3_mouse_steer_center", "PS3_MOUSE_STEER_CENTER", P_ALL, 9, K_CHOICE, S_LIST, true, { "Mouse returns to centre", "鼠标自动回正", "Centrado del ratón", "Mouse volta ao centro", "Retour de la souris au centre", "Ritorno al centro del mouse", "Maus kehrt zur Mitte zurück", "Возвращение мыши в центр" }, "PS3_MOUSE_STEER=1", 0, "", "", 0, 0, 0, 0, 0, k_v114, 4 },
    { "pad_cursor_clip", "PAD_CURSOR_CLIP", P_ALL, 9, K_TOGGLE, S_LIST, true, { "Keep mouse in window", "鼠标限制在窗口内", "Ratón dentro de la ventana", "Mouse preso na janela", "Souris dans la fenêtre", "Mouse nella finestra", "Maus im Fenster halten", "Удерживать мышь в окне" }, "windows", 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "pad_background", "PAD_BACKGROUND", P_ALL, 9, K_TOGGLE, S_LIST, true, { "Controller in the background", "后台使用手柄", "Mando en segundo plano", "Controle em segundo plano", "Manette en arrière-plan", "Controller in background", "Controller im Hintergrund", "Геймпад в фоне" }, 0, 0, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_menu_pad", "GT5_MENU_PAD", P_ALL, 9, K_CHOICE, S_LIST, true, { "Menu buttons", "菜单按键", "Botones del menú", "Botões do menu", "Boutons du menu", "Tasti del menu", "Menütasten", "Кнопки меню" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v117, 4 },
    { "gt5_pad_shortcuts", "GT5_PAD_SHORTCUTS", P_ALL, 9, K_CHOICE, S_LIST, true, { "Controller shortcuts", "手柄快捷键", "Atajos del mando", "Atalhos do controle", "Raccourcis de la manette", "Scorciatoie del controller", "Controller-Kurzbefehle", "Быстрые кнопки геймпада" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v118, 2 },
    { "renderer", "GT5_RENDERER", P_ALL, 10, K_CHOICE, S_LIST, false, { "Renderer", "渲染器", "Renderizador", "Renderizador", "Moteur de rendu", 0, 0, "Рендерер" }, "windows", 0, "", "", 0, 0, 0, 0, 0, k_v119, 2 },
    { "rsx_scene", "RSX_SCENE", P_ALL, 10, K_CHOICE, S_LIST, false, { "Fast drawing", "快速绘制", "Dibujado rápido", "Desenho rápido", "Rendu rapide", "Rendering veloce", "Schnelles Zeichnen", "Быстрая отрисовка" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v120, 2 },
    { "country", "PS3_NP_COUNTRY", P_ALL, 10, K_CHOICE, S_LIST, false, { "Country", "国家/地区", "País", "País", "Pays", "Paese", "Land", "Страна" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v121, 62 },
    { "gt5_telemetry", "GT5_TELEMETRY", P_ALL, 10, K_CHOICE, S_LIST, true, { "Telemetry", "遥测", "Telemetría", "Telemetria", "Télémétrie", "Telemetria", "Telemetrie", "Телеметрия" }, 0, [] { return (bool)(gt5_telemetry_found()); }, "", "", 0, 0, 0, 0, 0, k_v122, 4 },
    { "shot", "", P_ALL, 10, K_ACTION, S_LIST, true, { "Screenshot", "截图", "Captura de pantalla", "Captura de tela", "Capture d'écran", "Cattura schermo", "Bildschirmfoto", "Скриншот" }, 0, 0, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "record", "", P_ALL, 10, K_ACTION, S_LIST, true, { "Record video", "录制视频", "Grabar vídeo", "Gravar vídeo", "Enregistrer une vidéo", "Registra video", "Video aufnehmen", "Запись видео" }, 0, 0, "", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_dashboard", "GT5_DASHBOARD", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Phone dashboard", "手机仪表盘", "Panel en el móvil", "Painel no celular", "Tableau de bord mobile", "Cruscotto sul telefono", "Handy-Anzeige", "Приборы на телефоне" }, 0, [] { return (bool)(gt5_telemetry_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_lap_lines", "GT5_LAP_LINES", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Lap comparison", "单圈对比", "Comparar vueltas", "Comparar voltas", "Comparer des tours", "Confronto giri", "Runden vergleichen", "Сравнение кругов" }, 0, [] { return (bool)(gt5_telemetry_race_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_engineer", "GT5_ENGINEER", P_ALL, 11, K_CHOICE, S_LIST, true, { "Race engineer", "比赛工程师", "Ingeniero de pista", "Engenheiro de corrida", "Ingénieur de course", "Ingegnere di pista", "Renningenieur", "Гоночный инженер" }, 0, [] { return (bool)(gt5_engineer_found()); }, "", "", 0, 0, 0, 0, 0, k_v127, 3 },
    { "gt5_engineer_voice", "GT5_ENGINEER_VOICE", P_ALL, 11, K_CHOICE, S_LIST, true, { "Engineer's messages", "工程师消息", "Mensajes del ingeniero", "Mensagens do engenheiro", "Messages de l'ingénieur", "Messaggi dell'ingegnere", "Meldungen des Ingenieurs", "Сообщения инженера" }, "!GT5_ENGINEER=", [] { return (bool)(gt5_engineer_found()); }, "", "", 0, 0, 0, 0, 0, k_v128, 3 },
    { "gt5_bumps", "GT5_BUMPS", P_ALL, 11, K_CHOICE, S_LIST, true, { "Bump strength", "颠簸强度", "Fuerza de los baches", "Força dos solavancos", "Force des bosses", "Forza delle buche", "Stärke der Stöße", "Сила толчков" }, 0, [] { return (bool)(gt5_bumps_found()); }, "", "", 0, 0, 0, 0, 0, k_v129, 4 },
    { "gt5_hud_radar_keep", "GT5_HUD_RADAR_KEEP", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Radar with the HUD hidden", "隐藏HUD时显示雷达", "Radar con el HUD oculto", "Radar com o HUD oculto", "Radar sans le HUD", "Radar con HUD nascosto", "Radar bei verstecktem HUD", "Радар при скрытом HUD" }, "!GT5_HUD_RADAR=", [] { return (bool)(gt5_radar_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_rain", "GT5_RAIN", P_ALL, 11, K_CHOICE, S_LIST, true, { "Rain on any track", "任何赛道下雨", "Lluvia en cualquier circuito", "Chuva em qualquer pista", "Pluie sur tous les circuits", "Pioggia su ogni pista", "Regen auf jeder Strecke", "Дождь на любой трассе" }, 0, [] { return (bool)(gt5_rain_found()); }, "", "", 0, 0, 0, 0, 0, k_v131, 3 },
    { "gt5_hard_mode", "GT5_HARD_MODE", P_ALL, 11, K_CHOICE, S_LIST, true, { "Hard mode", "困难模式", "Modo difícil", "Modo difícil", "Mode difficile", "Modalità difficile", "Harter Modus", "Сложный режим" }, 0, [] { return (bool)(gt5_hardmode_found()); }, "", "", 0, 0, 0, 0, 0, k_v132, 3 },
    { "gt5_hardcore", "GT5_HARDCORE", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Hardcore career", "硬核生涯", "Carrera extrema", "Carreira extrema", "Carrière extrême", "Carriera estrema", "Hardcore-Karriere", "Хардкорная карьера" }, 0, [] { return (bool)(gt5_hardcore_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_psp_cars", "GT5_PSP_CARS", P_ALL, 11, K_CHOICE, S_LIST, false, { "PSP cars in Arcade Mode", "街机模式中的 PSP 车辆", "Coches de PSP en Arcade", "Carros do PSP no Arcade", "Voitures PSP en Arcade", "Auto PSP in Arcade", "PSP-Autos im Arcade-Modus", "Машины с PSP в аркаде" }, 0, [] { return (bool)(gt5_pspcars_found()); }, "", "", 0, 0, 0, 0, 0, k_v134, 4 },
    { "gt5_ghost_race", "GT5_GHOST_RACE", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Race the ghosts", "与幽灵车赛跑", "Correr contra fantasmas", "Correr contra fantasmas", "Course contre les fantômes", "Corsa con i fantasmi", "Gegen Ghosts fahren", "Гонка с призраками" }, 0, [] { return (bool)(gt5_radar_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_room_card", "GT5_ROOM_CARD", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Player card", "玩家名片", "Tarjeta de jugador", "Cartão do jogador", "Carte de joueur", "Scheda giocatore", "Spielerkarte", "Карточка игрока" }, "GT5_LAN=1", [] { return (bool)(gt5_room_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_party", "GT5_PARTY", P_ALL, 11, K_CHOICE, S_LIST, true, { "Party game", "派对游戏", "Juego de grupo", "Jogo em grupo", "Jeu de groupe", "Gioco di gruppo", "Partyspiel", "Игра для компании" }, "GT5_LAN=1", [] { return (bool)(gt5_radar_found()); }, "", "", 0, 0, 0, 0, 0, k_v137, 5 },
    { "gt5_split_bots", "GT5_SPLIT_BOTS", P_ALL, 11, K_CHOICE, S_LIST, false, { "Split screen opponents", "分屏对手", "Rivales en pantalla dividida", "Rivais em tela dividida", "Adversaires en écran partagé", "Avversari a schermo diviso", "Gegner im Splitscreen", "Соперники на разделённом экране" }, 0, [] { return (bool)(gt5_splitbots_found()); }, "", "", 0, 0, 0, 0, 0, k_v138, 6 },
    { "gt5_fine_glass", "GT5_FINE_GLASS", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Finer raindrops", "更精细的雨滴", "Gotas de lluvia más finas", "Gotas de chuva mais finas", "Gouttes de pluie plus fines", "Gocce di pioggia più fini", "Feinere Regentropfen", "Более чёткие капли дождя" }, 0, [] { return (bool)(gt5_fineglass_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_car_dirt", "GT5_CAR_DIRT", P_ALL, 11, K_CHOICE, S_LIST, true, { "Dirt on cars", "车身污渍", "Suciedad de los coches", "Sujeira nos carros", "Saleté des voitures", "Sporco sulle auto", "Schmutz auf Autos", "Грязь на машинах" }, 0, [] { return (bool)(gt5_cardirt_found()); }, "", "", 0, 0, 0, 0, 0, k_v140, 5 },
    { "gt5_dirt_limit", "GT5_DIRT_LIMIT", P_ALL, 11, K_CHOICE, S_LIST, true, { "Dirt limit", "污渍上限", "Suciedad máxima", "Sujeira máxima", "Saleté maximale", "Sporco massimo", "Höchstens so schmutzig", "Предел загрязнения" }, 0, [] { return (bool)(gt5_cardirt_found()); }, "", "", 0, 0, 0, 0, 0, k_v141, 4 },
    { "gt5_car_marks", "GT5_CAR_MARKS", P_ALL, 11, K_CHOICE, S_LIST, true, { "Scratches", "刮痕", "Arañazos", "Arranhões", "Rayures", "Graffi", "Kratzer", "Царапины" }, 0, [] { return (bool)(gt5_cardirt_found()); }, "", "", 0, 0, 0, 0, 0, k_v142, 4 },
    { "gt5_menu_style", "GT5_MENU_STYLE", P_ALL, 11, K_CHOICE, S_LIST, true, { "Menu style", "菜单风格", "Estilo de los menús", "Estilo dos menus", "Style des menus", "Stile dei menu", "Menüstil", "Стиль меню" }, 0, 0, "", "", 0, 0, 0, 0, 0, k_v143, 4 },
    { "gt5_highlights", "GT5_HIGHLIGHTS", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Highlights", "精彩片段", "Momentos destacados", "Melhores momentos", "Temps forts", "Momenti salienti", 0, "Лучшие моменты" }, "windows", [] { return (bool)(gt5_telemetry_race_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
    { "gt5_chat", "GT5_CHAT", P_ALL, 11, K_TOGGLE, S_LIST, true, { "Twitch chat votes", "Twitch 聊天投票", "Votos del chat de Twitch", "Votos do chat da Twitch", "Votes du chat Twitch", "Voti della chat Twitch", "Twitch-Chat stimmt ab", "Голосование чата Twitch" }, 0, [] { return (bool)(gt5_telemetry_race_found()); }, "1", "", 0, 0, 0, 0, 0, 0, 0 },
};

}  // namespace gt5m
