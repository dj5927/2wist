// Banana OS reads "language" in settings.conf, using the filename stem from
// /usr/share/banana/lang. The separate DS firmware setting is unrelated.
#include "ui_lang.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

int language = KOREAN;
static const char *const codes[LANGUAGES] = {"ko","en","de","es","fi","it","pt-br","ru","zh-cn","zh-hant"};

int ui_language_id(const char *code) {
    char key[32] = {0};
    if (!code) return SYSTEM_LANG;
    code += strspn(code, " \t");
    size_t n = strcspn(code, ".# \t\r\n");
    if (!n || n >= sizeof key) return SYSTEM_LANG;
    memcpy(key, code, n);
    key[n] = 0;
    for (char *p = key; *p; ++p) if (*p == '_') *p = '-';
    if (!strcasecmp(key, "zh-tw") || !strcasecmp(key, "zh-hk") ||
        !strcasecmp(key, "zh-hant") || !strncasecmp(key, "zh-hant-", 8)) return ZH_HANT;
    if (!strcasecmp(key, "zh") || !strcasecmp(key, "zh-hans") || !strncasecmp(key, "zh-hans-", 8)) return ZH_CN;
    for (int i = 0; i < LANGUAGES; ++i)
        if (!strcasecmp(key, codes[i]) || (strlen(codes[i]) == 2 && key[2] == '-' && !strncasecmp(key, codes[i], 2))) return i;
    return SYSTEM_LANG;
}
const char *ui_language_code(int pref) {
    return pref >= 0 && pref < LANGUAGES ? codes[pref] : "system";
}
void ui_select_language(int pref, const char *root) {
    if (pref >= 0 && pref < LANGUAGES) { language = pref; return; }
    language = ENGLISH;
    char path[640], line[1024];
    if (snprintf(path, sizeof path, "%s/data/banana/settings.conf", root) >= (int)sizeof path) return;
    FILE *fp = fopen(path, "r");
    if (!fp) return;
    while (fgets(line, sizeof line, fp)) {
        char *key = line + strspn(line, " \t");
        if (strncmp(key, "language", 8)) continue;
        key += 8;
        key += strspn(key, " \t");
        if (*key != '=') continue;
        int id = ui_language_id(key + 1);
        language = id == SYSTEM_LANG ? ENGLISH : id;
    }
    fclose(fp);
}

// Only fixed labels, never game names, filenames or settings keys.
// Numeric values and pad button symbols are shared across languages.
static const char *const labels[][LANGUAGES] = {
    {"공통", "General", "Allg.", "General", "Yleiset", "Generali", "Geral", "Общие", "常规", "一般"},
    {"그래픽", "Graphics", "Grafik", "Gráficos", "Kuva", "Grafica", "Vídeo", "Графика", "图像", "圖像"},
    {"조작", "Controls", "Tasten", "Control", "Ohjaus", "Comandi", "Controle", "Ввод", "操作", "操作"},
    {"시스템", "System", "System", "Sistema", "Laite", "Sistema", "Sistema", "Система", "系统", "系統"},
    {"버튼 배치", "Button layout", "Tastenbelegung", "Asignar botones", "Painikkeet", "Mappa tasti", "Mapear botões", "Кнопки", "按键映射", "按鍵對應"},
    {"게임 버튼마다 누를 기기 버튼", "Map each PS2 button to a device button", "PS2-Tasten den Gerätetasten zuordnen", "Asigna cada botón de PS2 a un botón del dispositivo", "Valitse laitteen painike kullekin PS2-painikkeelle", "Assegna i tasti PS2 ai tasti del dispositivo", "Atribua cada botão do PS2 a um botão do aparelho", "Назначьте кнопки устройства для PS2", "为每个 PS2 按键分配设备按键", "為每個 PS2 按鍵指定裝置按鍵"},
    {"누를 기기 버튼", "Device button", "Gerätetaste", "Botón del dispositivo", "Laitteen painike", "Tasto del dispositivo", "Botão do aparelho", "Кнопка устройства", "设备按键", "裝置按鍵"},
    {"없음", "None", "Keine", "Ninguno", "Ei mitään", "Nessuno", "Nenhum", "Нет", "无", "無"},
    {"절반 그리기", "Half drawing", "Halbe Bildrate", "Dibujar la mitad", "Puolita ruutunopeus", "Dimezza i fotogrammi", "Desenhar metade", "Вывод через кадр", "隔帧绘制", "隔格繪製"},
    {"그림을 두 번에 한 번만 그림", "Draw every other frame", "Nur jedes zweite Bild zeichnen", "Dibuja uno de cada dos fotogramas", "Piirrä joka toinen ruutu", "Disegna un fotogramma su due", "Desenha um quadro a cada dois", "Отрисовка каждого второго кадра", "每两帧只绘制一帧", "每兩格只繪製一格"},
    {"새 픽셀 방식", "New pixel method", "Neue Pixelmethode", "Nuevo método de píxeles", "Uusi pikselitapa", "Nuovo metodo pixel", "Novo método de pixels", "Новый метод пикселей", "新像素算法", "新像素演算法"},
    {"빠름, 색이 아주 조금 달라짐", "Faster, with slight color changes", "Schneller, Farben weichen leicht ab", "Más rápido, con leves cambios de color", "Nopeampi, värit voivat muuttua hieman", "Più veloce, i colori cambiano leggermente", "Mais rápido, com pequenas diferenças de cor", "Быстрее, цвета могут немного отличаться", "速度更快，颜色略有差异", "速度更快，顏色略有差異"},
    {"EE 클럭 비율", "EE cycle rate", "EE-Taktrate", "Frecuencia de EE", "EE-kellotaajuus", "Frequenza EE", "Frequência do EE", "Частота EE", "EE 频率", "EE 頻率"},
    {"낮추면 빨라질 수 있고 게임이 깨질 수 있음", "Lower values may speed up or break the game", "Weniger kann helfen, aber Spielfehler verursachen", "Reducirlo puede acelerar el juego o causar fallos", "Pienentäminen voi nopeuttaa peliä tai aiheuttaa virheitä", "Ridurre può velocizzare il gioco o causare errori", "Reduzir pode acelerar o jogo ou causar falhas", "Снижение может ускорить игру или вызвать сбои", "降低可能加速游戏，也可能导致异常", "降低可能加速遊戲，也可能導致異常"},
    {"EE 사이클 건너뛰기", "EE cycle skip", "EE-Zyklen überspringen", "Saltar ciclos de EE", "Ohita EE-jaksoja", "Salta cicli EE", "Pular ciclos do EE", "Пропуск циклов EE", "跳过 EE 周期", "略過 EE 週期"},
    {"무거운 게임용, 게임이 깨질 수 있음", "For demanding games, may cause glitches", "Für anspruchsvolle Spiele, kann Fehler verursachen", "Para juegos exigentes, puede causar errores", "Raskaille peleille, voi aiheuttaa virheitä", "Per giochi pesanti, può causare errori", "Para jogos pesados, pode causar falhas", "Для тяжёлых игр, возможны сбои", "适用于高负载游戏，可能导致异常", "適用於高負載遊戲，可能導致異常"},
    {"속도 숫자 보기", "Show speed", "Tempo anzeigen", "Mostrar velocidad", "Näytä nopeus", "Mostra velocità", "Mostrar velocidade", "Показ скорости", "显示速度", "顯示速度"},
    {"위 화면 구석에", "In a corner of the top screen", "In der Ecke des oberen Bildschirms", "En la esquina de la pantalla superior", "Ylänäytön kulmassa", "In un angolo dello schermo superiore", "No canto da tela superior", "В углу верхнего экрана", "在上屏角落显示", "在上螢幕角落顯示"},
    {"화면 자동 끄기", "Screen off when idle", "Bildschirm bei Inaktivität aus", "Apagar pantalla sin uso", "Näyttö pois käyttämättä", "Spegni schermo se inattivo", "Desligar tela sem uso", "Автоотключение экрана", "闲置时关闭屏幕", "閒置時關閉螢幕"},
    {"누르지 않으면 불빛만 끔, 게임은 계속", "Only the light goes off, the game goes on", "Nur das Licht geht aus, das Spiel läuft weiter", "Solo se apaga la luz, el juego sigue", "Vain valo sammuu, peli jatkuu", "Si spegne solo la luce, il gioco continua", "Só a luz apaga, o jogo continua", "Гаснет только подсветка, игра продолжается", "仅关闭背光，游戏继续运行", "僅關閉背光，遊戲繼續執行"},
    {"1분", "1 min", "1 Min.", "1 min", "1 min", "1 min", "1 min", "1 мин", "1 分钟", "1 分鐘"},
    {"3분", "3 min", "3 Min.", "3 min", "3 min", "3 min", "3 min", "3 мин", "3 分钟", "3 分鐘"},
    {"5분", "5 min", "5 Min.", "5 min", "5 min", "5 min", "5 min", "5 мин", "5 分钟", "5 分鐘"},
    {"10분", "10 min", "10 Min.", "10 min", "10 min", "10 min", "10 min", "10 мин", "10 分钟", "10 分鐘"},
    {"15분", "15 min", "15 Min.", "15 min", "15 min", "15 min", "15 min", "15 мин", "15 分钟", "15 分鐘"},
    {"30분", "30 min", "30 Min.", "30 min", "30 min", "30 min", "30 min", "30 мин", "30 分钟", "30 分鐘"},
    {"BIOS 파일이 없어 시작할 수 없습니다", "No BIOS file, the game cannot start", "Keine BIOS-Datei, Start nicht möglich", "Falta el archivo BIOS, no se puede iniciar", "BIOS-tiedosto puuttuu, peli ei käynnisty", "Manca il file BIOS, impossibile avviare", "Falta o arquivo de BIOS, não é possível iniciar", "Нет файла BIOS, игру нельзя запустить", "缺少 BIOS 文件，无法启动游戏", "缺少 BIOS 檔案，無法啟動遊戲"},
    {"게임 실행 준비", "Before you play", "Vor dem Start", "Antes de jugar", "Ennen pelaamista", "Prima di giocare", "Antes de jogar", "Перед запуском", "启动准备", "啟動準備"},
    {"PS2 BIOS가 필요합니다", "A PS2 BIOS is needed", "PS2-BIOS erforderlich", "Se necesita un BIOS de PS2", "PS2:n BIOS tarvitaan", "Serve un BIOS PS2", "É preciso um BIOS de PS2", "Нужен BIOS от PS2", "需要 PS2 BIOS", "需要 PS2 BIOS"},
    {"BIOS를 찾았습니다", "BIOS found", "BIOS gefunden", "BIOS encontrado", "BIOS löytyi", "BIOS trovato", "BIOS encontrado", "BIOS найден", "已找到 BIOS", "已找到 BIOS"},
    {"내 PS2에서 추출한 파일", "Dumped from your PS2", "Aus deiner PS2 ausgelesen", "Extraído de tu PS2", "Kopioitu omasta PS2:sta", "Estratto dalla tua PS2", "Extraído do seu PS2", "Снят с вашей PS2", "从自己的 PS2 提取", "從自己的 PS2 擷取"},
    {"SD카드", "SD card", "SD-Karte", "Tarjeta SD", "SD-kortti", "Scheda SD", "Cartão SD", "SD-карта", "SD 卡", "SD 卡"},
    {"한 번만 넣으면 됩니다", "You only do this once", "Nur einmal nötig", "Solo hace falta una vez", "Tämä tehdään vain kerran", "Basta farlo una volta", "Só é preciso fazer uma vez", "Это нужно сделать один раз", "只需放入一次", "只需放入一次"},
    {"다음부터는 묻지 않습니다", "You will not be asked again", "Du wirst nicht erneut gefragt", "No se volverá a pedir", "Tätä ei kysytä uudelleen", "Non verrà più richiesto", "Não será pedido de novo", "Больше спрашивать не будем", "以后不再询问", "之後不再詢問"},
    {"이 파일로는 게임을 시작할 수 없습니다", "Games cannot start with this file", "Mit dieser Datei starten keine Spiele", "Los juegos no arrancan con este archivo", "Pelit eivät käynnisty tällä tiedostolla", "I giochi non partono con questo file", "Os jogos não iniciam com este arquivo", "С этим файлом игры не запустятся", "无法用此文件启动游戏", "無法用此檔案啟動遊戲"},
    {"BIOS 넣기", "Add a BIOS", "BIOS hinzufügen", "Añadir BIOS", "Lisää BIOS", "Aggiungi BIOS", "Adicionar BIOS", "Добавить BIOS", "放入 BIOS", "放入 BIOS"},
    {"내 PS2에서 추출한 .bin 파일을 준비하세요", "Get the .bin file dumped from your own PS2", ".bin-Datei aus deiner eigenen PS2 bereithalten", "Prepara el archivo .bin extraído de tu PS2", "Ota esiin omasta PS2:sta kopioitu .bin-tiedosto", "Prepara il file .bin estratto dalla tua PS2", "Prepare o arquivo .bin extraído do seu PS2", "Подготовьте файл .bin, снятый с вашей PS2", "准备从自己的 PS2 提取的 .bin 文件", "準備從自己的 PS2 擷取的 .bin 檔案"},
    {"내 PS2에서 추출한 다른 .bin 파일을 준비하세요", "Get another .bin file dumped from your own PS2", "Andere .bin-Datei aus deiner eigenen PS2 bereithalten", "Prepara otro archivo .bin extraído de tu PS2", "Ota esiin toinen omasta PS2:sta kopioitu .bin-tiedosto", "Prepara un altro file .bin estratto dalla tua PS2", "Prepare outro arquivo .bin extraído do seu PS2", "Подготовьте другой файл .bin, снятый с вашей PS2", "准备另一个从自己的 PS2 提取的 .bin 文件", "準備另一個從自己的 PS2 擷取的 .bin 檔案"},
    {"SD카드의 이 폴더에 넣으세요", "Put it in this folder on the SD card", "In diesen Ordner auf der SD-Karte legen", "Ponlo en esta carpeta de la tarjeta SD", "Laita se tähän SD-kortin kansioon", "Mettilo in questa cartella della scheda SD", "Coloque nesta pasta do cartão SD", "Поместите его в эту папку на SD-карте", "放入 SD 卡的此文件夹", "放入 SD 卡的此資料夾"},
    {"파일을 넣으면 자동으로 찾아 게임을 시작합니다", "It is then found and the game starts by itself", "Dann wird sie erkannt und das Spiel startet", "Se detectará y el juego empezará solo", "Se löytyy ja peli käynnistyy itsestään", "Verrà trovato e il gioco partirà da solo", "Ele será encontrado e o jogo iniciará sozinho", "Файл найдётся сам, и игра запустится", "放入后会自动识别并启动游戏", "放入後會自動辨識並啟動遊戲"},
    {"아직 BIOS 파일을 찾지 못했습니다", "No BIOS file found yet", "Noch keine BIOS-Datei gefunden", "Aún no se ha encontrado un BIOS", "BIOS-tiedostoa ei ole vielä löytynyt", "Nessun file BIOS trovato finora", "Nenhum arquivo de BIOS encontrado ainda", "Файл BIOS пока не найден", "尚未找到 BIOS 文件", "尚未找到 BIOS 檔案"},
    {"%s 파일은 쓸 수 없습니다", "%s cannot be used", "%s ist nicht verwendbar", "%s no es válido", "%s ei kelpaa", "%s non è utilizzabile", "%s não pode ser usado", "%s не подходит", "无法使用 %s", "無法使用 %s"},
    {"%s 시작하는 중", "Starting %s", "%s wird gestartet", "Iniciando %s", "Käynnistetään %s", "Avvio di %s", "Iniciando %s", "Запуск: %s", "正在启动 %s", "正在啟動 %s"},
    {"BIOS를 복사하지 못했습니다. 카드 공간을 확인하세요", "The BIOS could not be copied. Check the free space", "BIOS nicht kopiert. Freien Speicher prüfen", "No se pudo copiar el BIOS. Revisa el espacio libre", "BIOSia ei voitu kopioida. Tarkista vapaa tila", "BIOS non copiato. Controlla lo spazio libero", "Não foi possível copiar o BIOS. Verifique o espaço", "Не удалось скопировать BIOS. Проверьте место", "无法复制 BIOS，请检查剩余空间", "無法複製 BIOS，請檢查剩餘空間"},
    {"쓸 수 없는 BIOS 파일입니다", "This BIOS file cannot be used", "Diese BIOS-Datei ist nicht verwendbar", "Este archivo BIOS no es válido", "Tätä BIOS-tiedostoa ei voi käyttää", "File BIOS non utilizzabile", "Este arquivo de BIOS não pode ser usado", "Этот файл BIOS не подходит", "无法使用此 BIOS 文件", "無法使用此 BIOS 檔案"},
    {"게임을 시작하지 못했습니다", "The game could not be started", "Das Spiel konnte nicht gestartet werden", "No se pudo iniciar el juego", "Peliä ei voitu käynnistää", "Impossibile avviare il gioco", "Não foi possível iniciar o jogo", "Не удалось запустить игру", "无法启动游戏", "無法啟動遊戲"},
    {"빨리 감기 속도", "Fast-forward speed", "Vorlauftempo", "Velocidad de avance", "Pikakelauksen nopeus", "Velocità avanzamento", "Velocidade de avanço", "Скорость перемотки", "快进速度", "快轉速度"},
    {"빨리 감기를 켰을 때의 최고 속도", "Maximum speed during fast-forward", "Höchstgeschwindigkeit beim Vorlauf", "Velocidad máxima al avanzar", "Pikakelauksen enimmäisnopeus", "Velocità massima in avanzamento rapido", "Limite de velocidade ao avançar", "Предел скорости при перемотке", "快进时的最高速度", "快轉時的最高速度"},
    {"줄무늬 없애기", "Deinterlacing", "Deinterlacing", "Desentrelazado", "Lomituksen poisto", "Deinterlacciamento", "Desentrelaçamento", "Деинтерлейсинг", "去隔行", "去交錯"},
    {"움직일 때 생기는 가로줄", "Reduce horizontal lines in motion", "Horizontale Linien bei Bewegung mindern", "Reduce líneas horizontales en movimiento", "Vähentää vaakaviivoja liikkeessä", "Riduce le righe orizzontali in movimento", "Reduz linhas horizontais em movimento", "Убирает полосы при движении", "减少运动时的横纹", "減少移動時的橫紋"},
    {"색 섞기", "Blending accuracy", "Farbmischung", "Precisión de mezcla", "Värien sekoitus", "Precisione colori", "Precisão da mistura", "Смешивание цветов", "混合精度", "混合精度"},
    {"높을수록 정확하고 느림", "Higher is more accurate but slower", "Höher ist genauer, aber langsamer", "Más precisión reduce la velocidad", "Suurempi on tarkempi mutta hitaampi", "Più precisione riduce la velocità", "Maior precisão reduz a velocidade", "Выше — точнее и медленнее", "越高越准确，速度越慢", "越高越準確，速度越慢"},
    {"그림 매끈하게", "Texture filtering", "Texturfilter", "Filtrado de texturas", "Tekstuurisuodatus", "Filtro texture", "Filtro de texturas", "Фильтрация текстур", "纹理过滤", "材質過濾"},
    {"넓은 화면 패치", "Widescreen patches", "Breitbild-Patches", "Parches panorámicos", "Laajakuvakorjaukset", "Patch widescreen", "Ajustes de tela ampla", "Широкоэкранные патчи", "宽屏补丁", "寬螢幕修補"},
    {"게임을 다시 켤 때 적용", "Takes effect when the game restarts", "Gilt ab dem nächsten Spielstart", "Se aplica al reiniciar el juego", "Tulee voimaan kun peli käynnistyy uudelleen", "Si applica al riavvio del gioco", "Aplicado ao reiniciar o jogo", "После перезапуска игры", "重启游戏后生效", "重新啟動遊戲後生效"},
    {"빠른 시작", "Fast boot", "Schnellstart", "Inicio rápido", "Pikakäynnistys", "Avvio rapido", "Início rápido", "Быстрый запуск", "快速启动", "快速啟動"},
    {"치트", "Cheats", "Cheats", "Trucos", "Huijaukset", "Trucchi", "Trapaças", "Читы", "金手指", "金手指"},
    {"치트 파일이 있는 게임만", "Only games with a cheat file", "Nur für Spiele mit Cheat-Datei", "Solo juegos con archivo de trucos", "Vain peleille, joilla on huijaustiedosto", "Solo giochi con file dei trucchi", "Só jogos com arquivo de trapaças", "Только для игр с файлом читов", "仅适用于有金手指文件的游戏", "僅適用於有金手指檔案的遊戲"},
    {"십자키", "D-pad", "Steuerkreuz", "Cruceta", "Ristiohjain", "Croce direzionale", "Direcional", "Крестовина", "方向键", "方向鍵"},
    {"우스틱이 없는 기기는 오른쪽 스틱으로", "Emulate a right stick on devices without one", "Rechten Stick bei Bedarf emulieren", "Emula la palanca derecha si no hay una", "Korvaa puuttuvan oikean sauvan", "Simula la levetta destra se manca", "Emule o analógico direito se não houver um", "Заменяет отсутствующий правый стик", "在没有右摇杆的设备上模拟右摇杆", "在沒有右搖桿的裝置上模擬右搖桿"},
    {"버튼으로 시점 조작", "Camera on buttons", "Kamera per Tasten", "Cámara con botones", "Kamera painikkeilla", "Telecamera sui tasti", "Câmera nos botões", "Камера на кнопках", "按键控制视角", "按鍵控制視角"},
    {"누른 채 X B Y A = 위 아래 왼쪽 오른쪽", "Hold and press X B Y A for up, down, left, right", "Halten und X B Y A für oben, unten, links, rechts", "Mantén y pulsa X B Y A para arriba, abajo, izq., der.", "Pidä pohjassa ja paina X B Y A (ylös, alas, vasen, oikea)", "Tieni premuto e usa X B Y A per su, giù, sinistra, destra", "Segure e use X B Y A para cima, baixo, esq., dir.", "Удерживайте и жмите X B Y A (вверх, вниз, влево, вправо)", "按住后用 X B Y A 控制上下左右", "按住後用 X B Y A 控制上下左右"},
    {"스틱 데드존", "Stick dead zone", "Stick-Totzone", "Zona muerta", "Sauvan kuollut alue", "Zona morta", "Zona morta", "Мёртвая зона стика", "摇杆死区", "搖桿死區"},
    {"스틱이 저절로 움직이면 올리기", "Increase if the stick drifts", "Bei Stick-Drift erhöhen", "Aumenta si la palanca se mueve sola", "Suurenna, jos sauva liikkuu itsestään", "Aumenta se la levetta si muove da sola", "Aumente se o analógico se mover sozinho", "Увеличьте при дрейфе стика", "摇杆漂移时调高", "搖桿飄移時調高"},
    {"오른쪽 스틱 감도", "Right stick sensitivity", "Rechter Stick, Empfindlichkeit", "Sensibilidad de palanca derecha", "Oikean sauvan herkkyys", "Sensibilità levetta destra", "Sensibilidade do analógico direito", "Чувствительность правого стика", "右摇杆灵敏度", "右搖桿靈敏度"},
    {"낮추면 시점이 천천히 돎", "Lower for slower camera movement", "Niedriger für langsamere Kamerabewegung", "Baja para girar más despacio", "Pienennä hidastaaksesi kameraa", "Riduci per ruotare più lentamente", "Reduza para girar a câmera mais devagar", "Уменьшите для медленного поворота камеры", "调低可减慢视角转动", "調低可減慢視角轉動"},
    {"항상", "Always", "Immer", "Siempre", "Aina", "Sempre", "Sempre", "Всегда", "始终", "一律"},
    {"약하게", "Mild", "Leicht", "Leve", "Lievä", "Lieve", "Leve", "Слабо", "低", "低"},
    {"중간", "Medium", "Mittel", "Medio", "Keskitaso", "Medio", "Médio", "Средне", "中", "中"},
    {"최대", "Maximum", "Maximal", "Máximo", "Suurin", "Massimo", "Máximo", "Максимум", "最大", "最大"},
    {"제한 없음", "No limit", "Unbegrenzt", "Sin límite", "Ei rajaa", "Illimitato", "Sem limite", "Без лимита", "无限制", "無限制"},
    {"자동", "Automatic", "Automatisch", "Auto", "Auto", "Auto", "Auto", "Авто", "自动", "自動"},
    {"그대로 겹침", "Weave", "Weave", "Weave", "Weave", "Weave", "Weave", "Weave", "编织", "編織"},
    {"줄 나누기", "Bob", "Bob", "Bob", "Bob", "Bob", "Bob", "Bob", "逐场", "逐場"},
    {"섞기", "Blend", "Mischen", "Mezclar", "Sekoitus", "Fusione", "Mistura", "Смешивание", "混合", "混合"},
    {"섞기 (정밀)", "Adaptive", "Adaptiv", "Adaptable", "Mukautuva", "Adattivo", "Adaptativo", "Адаптивно", "自适应", "自適應"},
    {"최소", "Minimum", "Minimal", "Mínimo", "Pienin", "Minimo", "Mínimo", "Минимум", "最低", "最低"},
    {"기본", "Basic", "Einfach", "Básico", "Perus", "Base", "Básico", "Базовая", "基础", "基本"},
    {"높음", "High", "Hoch", "Alto", "Korkea", "Alto", "Alto", "Высокая", "高", "高"},
    {"원래대로", "As the game", "Wie im Spiel", "Del juego", "Pelin mukaan", "Dal gioco", "Do jogo", "Как в игре", "跟随游戏", "依照遊戲"},
    {"오른쪽 스틱", "Right stick", "Rechter Stick", "Palanca der.", "Oikea sauva", "Levetta destra", "Analóg. dir.", "Правый стик", "右摇杆", "右搖桿"},
    {"왼쪽 스틱과 교체", "Swap left stick", "Links tauschen", "Cambiar izq.", "Vaihda vasen", "Scambia sx", "Trocar esq.", "Сменить лев.", "交换左摇杆", "交換左搖桿"},
    {"L2 누른 채", "Hold L2", "L2 halten", "Mantén L2", "Pidä L2", "Tieni L2", "Segure L2", "Зажать L2", "按住 L2", "按住 L2"},
    {"R2 누른 채", "Hold R2", "R2 halten", "Mantén R2", "Pidä R2", "Tieni R2", "Segure R2", "Зажать R2", "按住 R2", "按住 R2"},
    {"빨리 감기", "Fast-forward", "Vorlauf", "Avance rápido", "Pikakelaus", "Avanti veloce", "Avanço rápido", "Перемотка", "快进", "快轉"},
    {"아래 화면 끄기", "Turn off lower screen", "Unteren Bildschirm ausschalten", "Apagar pantalla inferior", "Sammuta alanäyttö", "Spegni schermo inferiore", "Desligar tela inferior", "Выключить нижний экран", "关闭下屏", "關閉下螢幕"},
    {"손가락을 대면 다시 켜짐", "Touch to turn it back on", "Zum Einschalten berühren", "Toca para volver a encenderla", "Käynnistä koskettamalla", "Tocca per riaccendere", "Toque para ligar de novo", "Коснитесь для включения", "轻触屏幕重新开启", "輕觸螢幕重新開啟"},
    {"끄기", "Turn off", "Ausschalten", "Apagar", "Sammuta", "Spegni", "Desligar", "Выключить", "关闭", "關閉"},
    {"스틱 보정", "Calibrate sticks", "Sticks kalibrieren", "Calibrar palancas", "Kalibroi sauvat", "Calibra levette", "Calibrar analógicos", "Калибровка стиков", "校准摇杆", "校正搖桿"},
    {"두 스틱을 끝까지 돌린 뒤 A", "Rotate both sticks fully, then press A", "Beide Sticks voll drehen, dann A", "Gira ambas palancas al máximo y pulsa A", "Kierrä molempia täysi ympyrä, paina A", "Ruota le due levette al massimo, poi A", "Gire os dois analógicos até o limite e aperte A", "Прокрутите оба стика по краю, затем A", "将两个摇杆沿边缘转一圈后按 A", "將兩個搖桿沿邊緣轉一圈後按 A"},
    {"스틱에서 손을 떼세요", "Let go of both sticks", "Beide Sticks loslassen", "Suelta ambas palancas", "Irrota ote sauvoista", "Rilascia le due levette", "Solte os dois analógicos", "Отпустите оба стика", "请松开两个摇杆", "請放開兩個搖桿"},
    {"잠시만", "Wait", "Warten", "Espera", "Odota", "Attendi", "Aguarde", "Ждите", "请稍候", "請稍候"},
    {"A 시작, X 지우기", "A Start, X Clear", "A Start, X Löschen", "A Iniciar, X Borrar", "A Aloita, X Poista", "A Avvia, X Elimina", "A Iniciar, X Apagar", "A Начать, X Сбросить", "A 开始，X 清除", "A 開始，X 清除"},
    {"A 저장", "A Save", "A Sichern", "A Guardar", "A Tallenna", "A Salva", "A Salvar", "A Сохранить", "A 保存", "A 儲存"},
    {"보정함", "Calibrated", "Kalibriert", "Calibrado", "Kalibroitu", "Calibrata", "Calibrado", "Готово", "已校准", "已校正"},
    {"안 함", "Not set", "Nicht gesetzt", "Sin ajustar", "Ei asetettu", "Non impostata", "Não definido", "Не задано", "未校准", "未校正"},
    {"다시 (끝까지)", "Try again", "Erneut", "Reintentar", "Yritä uudelleen", "Riprova", "Tentar de novo", "Повторить", "请重试", "請重試"},
    {"저장 못 함", "Save failed", "Fehler", "Error", "Virhe", "Errore", "Falha", "Ошибка", "保存失败", "儲存失敗"},
    {"저장함", "Saved", "Gesichert", "Guardado", "Tallennettu", "Salvato", "Salvo", "Сохранено", "已保存", "已儲存"},
    {"음량", "Volume", "Lautstärke", "Volumen", "Äänenvoimakkuus", "Volume", "Volume", "Громкость", "音量", "音量"},
    {"화면 밝기", "Brightness", "Helligkeit", "Brillo", "Kirkkaus", "Luminosità", "Brilho", "Яркость", "屏幕亮度", "螢幕亮度"},
    {"두 화면 모두", "Both screens", "Beide Bildschirme", "Ambas pantallas", "Molemmat näytöt", "Entrambi gli schermi", "Ambas as telas", "Оба экрана", "上下屏", "上下螢幕"},
    {"정보 없음", "Unavailable", "Keine Daten", "Sin datos", "Ei tietoja", "Nessun dato", "Sem dados", "Нет данных", "暂无数据", "無資料"},
    {"속도", "Speed", "Tempo", "Velocidad", "Nopeus", "Velocità", "Velocidade", "Скорость", "速度", "速度"},
    {"일시 정지", "Paused", "Pause", "Pausa", "Tauko", "Pausa", "Pausa", "Пауза", "暂停", "暫停"},
    {"누적 플레이", "Total", "Gesamt", "Total", "Yhteensä", "Totale", "Total", "Всего", "累计时间", "累計時間"},
    {"이번 플레이", "Session", "Sitzung", "Sesión", "Pelikerta", "Sessione", "Sessão", "Сеанс", "本次游戏", "本次遊玩"},
    {"슬롯 %d / 10", "Slot %d / 10", "Platz %d / 10", "Ranura %d / 10", "Paikka %d / 10", "Slot %d / 10", "Slot %d / 10", "Слот %d / 10", "存档 %d / 10", "存檔 %d / 10"},
    {"저장 중", "Saving", "Speichern", "Guardando", "Tallennetaan", "Salvataggio", "Salvando", "Сохранение", "保存中", "儲存中"},
    {"빈 슬롯", "Empty slot", "Leer", "Ranura vacía", "Tyhjä paikka", "Slot vuoto", "Slot vazio", "Пусто", "空存档", "空存檔"},
    {"방금 저장", "Just saved", "Gerade gespeichert", "Recién guardado", "Juuri tallennettu", "Appena salvato", "Salvo agora", "Только что", "刚刚保存", "剛剛儲存"},
    {"%ld분 전 저장", "Saved %ld min ago", "Vor %ld Min. gespeichert", "Guardado hace %ld min", "Tallennettu %ld min sitten", "Salvato %ld min fa", "Salvo há %ld min", "Сохранено %ld мин назад", "%ld 分钟前保存", "%ld 分鐘前儲存"},
    {"%ld시간 전 저장", "Saved %ld h ago", "Vor %ld Std. gespeichert", "Guardado hace %ld h", "Tallennettu %ld t sitten", "Salvato %ld h fa", "Salvo há %ld h", "Сохранено %ld ч назад", "%ld 小时前保存", "%ld 小時前儲存"},
    {"%ld일 전 저장", "Saved %ld d ago", "Vor %ld T. gespeichert", "Guardado hace %ld d", "Tallennettu %ld pv sitten", "Salvato %ld g fa", "Salvo há %ld d", "Сохранено %ld дн. назад", "%ld 天前保存", "%ld 天前儲存"},
    {"저장", "Save", "Sichern", "Guardar", "Tallenna", "Salva", "Salvar", "Сохранить", "保存", "儲存"},
    {"불러오기", "Load", "Laden", "Cargar", "Lataa", "Carica", "Carregar", "Загрузить", "读取", "讀取"},
    {"설정", "Settings", "Optionen", "Ajustes", "Asetukset", "Opzioni", "Ajustes", "Настройки", "设置", "設定"},
    {"나가기", "Exit", "Ende", "Salir", "Poistu", "Esci", "Sair", "Выход", "退出", "離開"},
    {"한 번 더 누르면 저장하지 않고 종료합니다", "Press again to exit without saving", "Erneut drücken, um ohne Speichern zu beenden", "Pulsa otra vez para salir sin guardar", "Poistu tallentamatta painamalla uudelleen", "Premi ancora per uscire senza salvare", "Aperte novamente para sair sem salvar", "Нажмите ещё раз для выхода без сохранения", "再次按下将不保存并退出", "再按一次將不儲存並離開"},
    {"한 번 더 누르면 현재 진행을 잃고 불러옵니다", "Press again to load and discard unsaved progress", "Erneut drücken, um zu laden und ungesicherten Fortschritt zu verwerfen", "Pulsa otra vez para cargar y perder el progreso no guardado", "Lataa ja hylkää tallentamaton edistyminen painamalla uudelleen", "Premi ancora per caricare e perdere i progressi non salvati", "Aperte novamente para carregar e descartar o progresso não salvo", "Повторное нажатие загрузит игру и отменит несохранённый прогресс", "再次按下将读取存档，未保存的进度会丢失", "再按一次將讀取存檔，未儲存的進度會遺失"},
    {"L / R   슬롯 이동       A   선택       B   계속하기", "L / R   Slot       A   Select       B   Resume", "L / R   Platz       A   Wählen       B   Weiter", "L / R   Ranura       A   Elegir       B   Seguir", "L / R   Paikka       A   Valitse       B   Jatka", "L / R   Slot       A   Scegli       B   Riprendi", "L / R   Slot       A   Escolher       B   Retomar", "L / R   Слот       A   Выбор       B   Продолжить", "L / R   存档       A   选择       B   继续", "L / R   存檔       A   選擇       B   繼續"},
    {"이 게임에만 적용", "This game only", "Nur für dieses Spiel", "Solo este juego", "Vain tämä peli", "Solo questo gioco", "Só este jogo", "Только эта игра", "仅当前游戏", "僅目前遊戲"},
    {"열기", "Open", "Öffnen", "Abrir", "Avaa", "Apri", "Abrir", "Открыть", "打开", "開啟"},
    {"바꾸기", "Change", "Ändern", "Cambiar", "Vaihda", "Cambia", "Alterar", "Изменить", "更改", "變更"},
    {"뒤로", "Back", "Zurück", "Atrás", "Takaisin", "Indietro", "Voltar", "Назад", "返回", "返回"},
    {"전체 따르기", "Use global", "Standard", "Usar global", "Oletus", "Predefinito", "Usar global", "Общие", "沿用全局", "使用全域"},
    {"켜짐", "On", "Ein", "Sí", "Päällä", "Sì", "Sim", "Вкл.", "开启", "開啟"},
    {"꺼짐", "Off", "Aus", "No", "Pois", "No", "Não", "Выкл.", "关闭", "關閉"},
    {"끔", "Off", "Aus", "No", "Pois", "No", "Não", "Выкл.", "关闭", "關閉"},
    {"느릴 때만", "When slow", "Bei Verzögerung", "Si va lento", "Hidastuessa", "Se lento", "Se lento", "При замедлении", "仅减速时", "僅減速時"},
    {"1.5배", "1.5x", "1.5x", "1.5x", "1.5x", "1.5x", "1.5x", "1.5x", "1.5x", "1.5x"},
    {"2배", "2x", "2x", "2x", "2x", "2x", "2x", "2x", "2x", "2x"},
    {"3배", "3x", "3x", "3x", "3x", "3x", "3x", "3x", "3x", "3x"},
    {"게임의 × 버튼", "PS2 · ×", "PS2 · ×", "PS2 · ×", "PS2 · ×", "PS2 · ×", "PS2 · ×", "PS2 · ×", "PS2 · ×", "PS2 · ×"},
    {"게임의 ○ 버튼", "PS2 · ○", "PS2 · ○", "PS2 · ○", "PS2 · ○", "PS2 · ○", "PS2 · ○", "PS2 · ○", "PS2 · ○", "PS2 · ○"},
    {"게임의 □ 버튼", "PS2 · □", "PS2 · □", "PS2 · □", "PS2 · □", "PS2 · □", "PS2 · □", "PS2 · □", "PS2 · □", "PS2 · □"},
    {"게임의 △ 버튼", "PS2 · △", "PS2 · △", "PS2 · △", "PS2 · △", "PS2 · △", "PS2 · △", "PS2 · △", "PS2 · △", "PS2 · △"},
    {"게임의 L1 버튼", "PS2 · L1", "PS2 · L1", "PS2 · L1", "PS2 · L1", "PS2 · L1", "PS2 · L1", "PS2 · L1", "PS2 · L1", "PS2 · L1"},
    {"게임의 R1 버튼", "PS2 · R1", "PS2 · R1", "PS2 · R1", "PS2 · R1", "PS2 · R1", "PS2 · R1", "PS2 · R1", "PS2 · R1", "PS2 · R1"},
    {"게임의 L2 버튼", "PS2 · L2", "PS2 · L2", "PS2 · L2", "PS2 · L2", "PS2 · L2", "PS2 · L2", "PS2 · L2", "PS2 · L2", "PS2 · L2"},
    {"게임의 R2 버튼", "PS2 · R2", "PS2 · R2", "PS2 · R2", "PS2 · R2", "PS2 · R2", "PS2 · R2", "PS2 · R2", "PS2 · R2", "PS2 · R2"},
    {"게임의 L3 버튼", "PS2 · L3", "PS2 · L3", "PS2 · L3", "PS2 · L3", "PS2 · L3", "PS2 · L3", "PS2 · L3", "PS2 · L3", "PS2 · L3"},
    {"게임의 R3 버튼", "PS2 · R3", "PS2 · R3", "PS2 · R3", "PS2 · R3", "PS2 · R3", "PS2 · R3", "PS2 · R3", "PS2 · R3", "PS2 · R3"},
    {"게임의 SELECT 버튼", "PS2 · SELECT", "PS2 · SELECT", "PS2 · SELECT", "PS2 · SELECT", "PS2 · SELECT", "PS2 · SELECT", "PS2 · SELECT", "PS2 · SELECT", "PS2 · SELECT"},
    {"게임의 START 버튼", "PS2 · START", "PS2 · START", "PS2 · START", "PS2 · START", "PS2 · START", "PS2 · START", "PS2 · START", "PS2 · START", "PS2 · START"},
    {"저장 슬롯", "Save slots", "Speicherplätze", "Ranuras", "Tallennukset", "Salvataggi", "Salvamentos", "Слоты", "存档槽", "存檔欄"},
    {"최근 저장", "Last save", "Zuletzt gespeichert", "Último guardado", "Viimeisin tallennus", "Ultimo salvataggio", "Último salvamento", "Сохранено", "最近保存", "最近儲存"},
    {"적용 대상", "Applies to", "Gilt für", "Se aplica a", "Kohde", "Vale per", "Aplicar a", "Для", "应用到", "套用至"},
    {"이 게임만", "This game only", "Nur dieses Spiel", "Solo este juego", "Vain tämä peli", "Solo questo gioco", "Só este jogo", "Только эта игра", "仅此游戏", "僅此遊戲"},
    {"전체 설정", "Global", "Global", "Global", "Yleinen", "Generale", "Global", "Общие", "全局", "全域"},
    {"기본값", "Default", "Standard", "Predeterminado", "Oletus", "Predefinito", "Padrão", "По умолчанию", "默认", "預設"},
    {"모두 그리기", "Every frame", "Alle Bilder", "Todos", "Kaikki ruudut", "Tutti", "Todos", "Все кадры", "每帧绘制", "每格繪製"},
    {"속도에 따라 전환", "As needed", "Bei Bedarf", "Según la velocidad", "Tarvittaessa", "Se necessario", "Se preciso", "По скорости", "按速度切换", "依速度切換"},
    {"절반만 그리기", "Every other frame", "Jedes zweite", "Uno de cada dos", "Joka toinen", "Uno su due", "Um em dois", "Через кадр", "隔帧绘制", "隔格繪製"},
    {"그린 화면", "Drawn", "Gezeichnet", "Dibujado", "Piirretty", "Disegnato", "Desenhado", "Отрисован", "已绘制", "已繪製"},
    {"건너뛴 화면", "Skipped", "Übersprungen", "Omitido", "Ohitettu", "Saltato", "Pulado", "Пропущен", "已跳过", "已略過"},
    {"모든 프레임을 그려 움직임을 부드럽게 보여 줍니다.", "Draw every frame for smoother motion.", "Alle Bilder für flüssige Bewegungen zeichnen.", "Dibuja todos los fotogramas para mayor fluidez.", "Piirrä kaikki ruudut liikkeen sulavoittamiseksi.", "Disegna tutti i fotogrammi per un movimento fluido.", "Desenha todos os quadros para um movimento suave.", "Вывод всех кадров для плавного движения.", "绘制每一帧，动作更流畅。", "繪製每一格，動作更流暢。"},
    {"속도가 떨어질 때만 한 프레임씩 건너뛰어 부하를 줄입니다.", "Skip every other frame only when the game slows down.", "Nur bei Verlangsamung jedes zweite Bild auslassen.", "Omite uno de cada dos fotogramas solo si el juego se ralentiza.", "Ohita joka toinen ruutu vain pelin hidastuessa.", "Salta un fotogramma su due solo se il gioco rallenta.", "Pula um quadro a cada dois somente se o jogo ficar lento.", "Пропуск каждого второго кадра только при замедлении.", "仅在游戏减速时跳过一半的帧。", "僅在遊戲減速時略過一半的畫面。"},
    {"두 프레임 중 하나만 그려 움직임이 덜 부드러울 수 있습니다.", "Draw every other frame. Motion may look less smooth.", "Nur jedes zweite Bild. Bewegungen können ruckeln.", "Dibuja la mitad. El movimiento puede perder fluidez.", "Piirrä joka toinen ruutu. Liike voi nykiä.", "Disegna un fotogramma su due. Movimenti meno fluidi.", "Desenha metade dos quadros. O movimento pode perder fluidez.", "Вывод через кадр. Движение может стать менее плавным.", "只绘制一半的帧，动作可能不够流畅。", "只繪製一半的畫面，動作可能較不流暢。"},
    {"기존 색상 처리", "Original color processing", "Bisherige Farben", "Colores originales", "Alkuperäiset värit", "Colori originali", "Cores originais", "Исходные цвета", "原有颜色处理", "原有色彩處理"},
    {"왼쪽 스틱", "Left stick", "Linker Stick", "Palanca izq.", "Vasen sauva", "Levetta sinistra", "Analóg. esq.", "Левый стик", "左摇杆", "左搖桿"},
    {"기기 설정", "Device", "Gerät", "Dispositivo", "Laite", "Dispositivo", "Aparelho", "Устройство", "设备", "裝置"},
    {"언어", "Language", "Sprache", "Idioma", "Kieli", "Lingua", "Idioma", "Язык", "语言", "語言"},
    {"테마", "Theme", "Design", "Tema", "Teema", "Tema", "Tema", "Тема", "主题", "主題"},
    {"이 기기에서 지원하는 언어", "Available languages", "Verfügbare Sprachen", "Idiomas disponibles", "Käytettävät kielet", "Lingue disponibili", "Idiomas disponíveis", "Доступные языки", "可用语言", "可用語言"},
    {"현재 선택", "Selected", "Auswahl", "Selección", "Valittu", "Selezione", "Seleção", "Выбрано", "当前选择", "目前選擇"},
    {"미리보기 없음", "No preview", "Kein Vorschaubild", "Sin vista previa", "Ei esikatselua", "Nessuna anteprima", "Sem prévia", "Нет снимка", "无预览", "無預覽"},
    {"슬롯 %d", "Slot %d", "Platz %d", "Ranura %d", "Paikka %d", "Slot %d", "Slot %d", "Слот %d", "存档 %d", "存檔 %d"},
    {"저장 장면", "Preview", "Vorschau", "Vista previa", "Esikatselu", "Anteprima", "Prévia", "Просмотр", "预览", "預覽"},
    {"저장 %d개", "Saves · %d", "Spielstände · %d", "Guardados · %d", "Tallennukset · %d", "Salvataggi · %d", "Salvos · %d", "Сохранения · %d", "存档数 · %d", "存檔數 · %d"},
    {"최신", "Latest", "Neueste", "Última", "Uusin", "Ultimo", "Recente", "Новый", "最新", "最新"},
    {"실행 중", "Starting…", "Startet…", "Iniciando…", "Käynnistyy…", "Avvio…", "Iniciando…", "Запуск…", "正在启动", "正在啟動"},
    {"일반 실행", "Start normally", "Normal starten", "Inicio normal", "Normaali käynnistys", "Avvio normale", "Início normal", "Обычный запуск", "正常启动", "正常啟動"},
    {"%d번 슬롯 불러오는 중", "Loading slot %d…", "Lade Platz %d…", "Cargando ranura %d…", "Ladataan paikkaa %d…", "Caricamento slot %d…", "Carregando slot %d…", "Загрузка слота %d…", "正在读取存档 %d", "正在讀取存檔 %d"},
    {"%d번 슬롯에서 이어하기", "Resume from slot %d", "Weiter ab Platz %d", "Continuar desde la ranura %d", "Jatka paikasta %d", "Riprendi dallo slot %d", "Continuar do slot %d", "Продолжить со слота %d", "从存档 %d 继续", "從存檔 %d 繼續"},
    {"슬롯 이동", "Change slot", "Platz wechseln", "Cambiar ranura", "Vaihda paikkaa", "Cambia slot", "Trocar slot", "Выбор слота", "切换存档", "切換存檔"},
    {"실행 방식", "Start mode", "Startmodus", "Modo de inicio", "Käynnistystapa", "Modalità avvio", "Modo de início", "Режим запуска", "启动方式", "啟動方式"},
    {"불러오기 실패", "Load failed", "Laden fehlgeschlagen", "Error al cargar", "Lataus epäonnistui", "Caricamento fallito", "Falha ao carregar", "Ошибка загрузки", "读取失败", "讀取失敗"},
    {"입력 예시", "Sample input", "Beispieleingabe", "Entrada de ejemplo", "Esimerkkisyöte", "Esempio di input", "Exemplo de entrada", "Пример ввода", "输入示例", "輸入範例"},
    {"게임 입력", "In game", "Im Spiel", "En el juego", "Pelissä", "Nel gioco", "No jogo", "В игре", "游戏内", "遊戲內"},
    {"원본", "Source", "Quelle", "Original", "Alkuperäinen", "Originale", "Original", "Исходное", "原始画面", "原始畫面"},
    {"일반 속도", "Normal speed", "Normales Tempo", "Velocidad normal", "Normaalinopeus", "Velocità normale", "Velocidade normal", "Обычная скорость", "正常速度", "正常速度"},
    {"효과 예시", "Example effect", "Beispieleffekt", "Efecto de ejemplo", "Esimerkkitehoste", "Effetto di esempio", "Exemplo de efeito", "Пример эффекта", "效果示例", "效果示例"},
    {"고급 설정", "Advanced", "Erweitert", "Avanzado", "Lisäasetukset", "Avanzate", "Avançado", "Расширенные", "高级设置", "進階設定"},
    {"그래픽, 처리 속도, 기기 연결", "Graphics, speed and devices", "Grafik, Tempo und Geräte", "Gráficos, velocidad y dispositivos", "Grafiikka, nopeus ja laitteet", "Grafica, velocità e dispositivi", "Gráficos, velocidade e dispositivos", "Графика, скорость и устройства", "画面、速度和设备", "畫面、速度與裝置"},
    {"내부 해상도", "Internal resolution", "Interne Auflösung", "Resolución interna", "Sisäinen tarkkuus", "Risoluzione interna", "Resolução interna", "Внутреннее разрешение", "内部分辨率", "內部解析度"},
    {"배율이 높을수록 GPU 부하 증가", "Higher scales increase GPU load", "Höhere Werte belasten die GPU", "Más resolución exige más GPU", "Suurempi tarkkuus kuormittaa GPU:ta", "Valori alti aumentano il carico GPU", "Valores altos exigem mais da GPU", "Выше масштаб — больше нагрузка на GPU", "倍数越高，GPU 负载越大", "倍率越高，GPU 負載越大"},
    {"화면비", "Aspect ratio", "Seitenverhältnis", "Relación de aspecto", "Kuvasuhde", "Rapporto schermo", "Proporção da tela", "Пропорции экрана", "画面比例", "畫面比例"},
    {"화면 채우기", "Stretch", "Strecken", "Estirar", "Venytä", "Estendi", "Esticar", "Растянуть", "拉伸", "拉伸"},
    {"비인터레이스 패치", "No-interlacing patches", "Vollbild-Patches", "Parches sin entrelazado", "Lomituksen poisto", "Patch progressiva", "Patches progressivos", "Патчи прогрессивной развёртки", "逐行扫描补丁", "逐行掃描補丁"},
    {"지원 게임에서 재시작 후 적용", "Restart a supported game to apply", "Bei unterstützten Spielen neu starten", "Reinicia un juego compatible", "Käynnistä tuettu peli uudelleen", "Riavvia un gioco compatibile", "Reinicie um jogo compatível", "Перезапустите совместимую игру", "重启支持的游戏后生效", "重啟支援的遊戲後生效"},
    {"디더링", "Dithering", "Dithering", "Tramado", "Sekoitusväritys", "Dithering", "Pontilhamento", "Дизеринг", "抖色", "抖色"},
    {"원본 크기", "Native", "Original", "Original", "Alkuperäinen", "Originale", "Original", "Исходный", "原始大小", "原始大小"},
    {"배율 연동", "Scaled", "Skaliert", "Escalado", "Skaalattu", "Scalato", "Ajustado", "С масштабом", "随倍率缩放", "依倍率縮放"},
    {"작은 점으로 색 띠를 줄임", "Fine dots reduce color bands", "Punkte mildern Farbstufen", "Los puntos reducen las bandas de color", "Pisteet pehmentävät värirajoja", "I punti attenuano le bande di colore", "Pontos reduzem faixas de cor", "Точки сглаживают полосы цвета", "用细点减少色带", "以細點減少色帶"},
    {"삼선형 필터링", "Trilinear filtering", "Trilineare Filterung", "Filtrado trilineal", "Trilineaarinen suodatus", "Filtro trilineare", "Filtro trilinear", "Трилинейная фильтрация", "三线性过滤", "三線性過濾"},
    {"멀어지는 표면의 경계를 부드럽게", "Smooth texture transitions in the distance", "Weiche Übergänge in der Ferne", "Suaviza cambios de textura a distancia", "Pehmentää tekstuureja etäällä", "Sfuma le transizioni in lontananza", "Suaviza transições à distância", "Смягчает переходы вдали", "平滑远处纹理的过渡", "平滑遠處紋理的過渡"},
    {"밉매핑", "Mipmapping", "Mipmapping", "Mapas MIP", "Mip-kartoitus", "Mipmapping", "Mipmapping", "MIP-текстуры", "多级纹理", "多層紋理"},
    {"멀리 있는 물체에 작은 그림 사용", "Use smaller textures for distant objects", "Kleinere Texturen in der Ferne", "Usa texturas menores a distancia", "Pienemmät tekstuurit etäällä", "Texture ridotte in lontananza", "Usa texturas menores à distância", "Уменьшает текстуры вдали", "远处物体使用较小的纹理", "遠處物件使用較小的紋理"},
    {"윤곽선의 계단 현상 완화", "Smooth jagged edges", "Glättet gezackte Kanten", "Suaviza los bordes dentados", "Pehmentää sahalaitoja", "Smussa i bordi frastagliati", "Suaviza bordas serrilhadas", "Сглаживает края", "平滑锯齿边缘", "平滑鋸齒邊緣"},
    {"이방성 필터링", "Anisotropic filtering", "Anisotrope Filterung", "Filtrado anisotrópico", "Anisotrooppinen suodatus", "Filtro anisotropico", "Filtro anisotrópico", "Анизотропная фильтрация", "各向异性过滤", "非等向性過濾"},
    {"비스듬한 바닥을 선명하게", "Sharpen surfaces viewed at an angle", "Schärft schräge Flächen", "Mejora superficies inclinadas", "Terävöittää vinoja pintoja", "Rende nitide le superfici inclinate", "Melhora superfícies inclinadas", "Повышает чёткость под углом", "使倾斜的地面更清晰", "讓傾斜地面更清晰"},
    {"GPU 읽기 방식", "GPU readback", "GPU-Rücklesen", "Lectura de GPU", "GPU-luku", "Lettura GPU", "Leitura da GPU", "Чтение из GPU", "GPU 回读", "GPU 回讀"},
    {"정확", "Accurate", "Genau", "Preciso", "Tarkka", "Precisa", "Precisa", "Точно", "精确", "精確"},
    {"읽기 차단", "No readbacks", "Kein Rücklesen", "Sin lecturas", "Ei lukua", "Nessuna lettura", "Sem leitura", "Без чтения", "禁止回读", "禁止回讀"},
    {"비동기", "Unsynchronized", "Unsynchronisiert", "Sin sincronizar", "Ei tahdistusta", "Non sincronizzata", "Sem sincronizar", "Без синхронизации", "不同步", "不同步"},
    {"변경하면 화면이 깨질 수 있음", "Changing this can cause visual glitches", "Änderung kann Bildfehler verursachen", "Puede causar fallos gráficos", "Voi aiheuttaa kuvavirheitä", "Può causare errori grafici", "Pode causar falhas gráficas", "Возможны ошибки изображения", "更改后可能出现画面错误", "變更後可能出現畫面錯誤"},
    {"VU1 스레드", "VU1 thread", "VU1-Thread", "Hilo VU1", "VU1-säie", "Thread VU1", "Thread VU1", "Поток VU1", "VU1 线程", "VU1 執行緒"},
    {"IOP 스레드", "IOP thread", "IOP-Thread", "Hilo IOP", "IOP-säie", "Thread IOP", "Thread IOP", "Поток IOP", "IOP 线程", "IOP 執行緒"},
    {"벡터 계산을 별도 스레드에서 처리", "Run vector math on a separate thread", "Vektorrechnung in eigenem Thread", "Calcula vectores en otro hilo", "Vektorilaskenta omassa säikeessä", "Calcoli vettoriali su un altro thread", "Cálculo vetorial em outra thread", "Векторные вычисления в отдельном потоке", "单独线程处理向量计算", "獨立執行緒處理向量計算"},
    {"입출력을 별도 스레드에서 처리", "Handle input and output on a separate thread", "Ein- und Ausgabe in eigenem Thread", "Procesa entradas y salidas en otro hilo", "Siirrä I/O omaan säikeeseen", "Gestisce I/O su un altro thread", "Entrada e saída em outra thread", "Ввод и вывод в отдельном потоке", "单独线程处理输入输出", "獨立執行緒處理輸入輸出"},
    {"VU1 즉시 처리", "Instant VU1", "Sofortige VU1", "VU1 instantánea", "Välitön VU1", "VU1 istantanea", "VU1 instantânea", "Мгновенный VU1", "即时 VU1", "即時 VU1"},
    {"벡터 계산 대기 시간 단축", "Reduce waits for vector calculations", "Weniger Wartezeit für Vektorrechnung", "Reduce la espera de cálculo vectorial", "Lyhennä vektorilaskennan odotusta", "Riduci l’attesa dei calcoli vettoriali", "Reduz a espera por cálculos vetoriais", "Сокращает ожидание вычислений", "减少向量计算等待时间", "減少向量計算等待時間"},
    {"렌더러", "Renderer", "Renderer", "Renderizador", "Piirtäjä", "Renderer", "Renderizador", "Рендерер", "渲染器", "算繪器"},
    {"소프트웨어", "Software", "Software", "Software", "Ohjelmisto", "Software", "Software", "Программный", "软件", "軟體"},
    {"소프트웨어 스레드", "Software threads", "Software-Threads", "Hilos de software", "Ohjelmistosäikeet", "Thread software", "Threads de software", "Потоки рендерера", "软件线程", "軟體執行緒"},
    {"소프트웨어 렌더러 전용", "Software renderer only", "Nur für Software-Renderer", "Solo para renderizado por software", "Vain ohjelmistopiirrolle", "Solo per rendering software", "Só para renderização por software", "Только для программного рендерера", "仅限软件渲染器", "僅適用於軟體算繪器"},
    {"코어 FPS 표시", "Core FPS", "Kern-FPS", "FPS del núcleo", "Ytimen FPS", "FPS del core", "FPS do núcleo", "FPS ядра", "核心帧率", "核心幀率"},
    {"2wist 속도 표시와 별도", "Independent of the 2wist speed display", "Unabhängig von der 2wist-Anzeige", "Independiente del indicador de 2wist", "Erillinen 2wist-nopeusnäytöstä", "Indipendente dall’indicatore di 2wist", "Independente do indicador do 2wist", "Отдельно от индикатора 2wist", "独立于 2wist 速度显示", "獨立於 2wist 速度顯示"},
    {"멀티탭", "Multitap", "Multitap", "Multitap", "Multitap", "Multitap", "Multitap", "Мультитап", "多手柄扩展", "多手把擴充"},
    {"추가 패드를 연결한 뒤 게임 재시작", "Connect extra controllers, then restart", "Weitere Controller anschließen und neu starten", "Conecta mandos y reinicia el juego", "Liitä ohjaimet ja käynnistä peli uudelleen", "Collega i controller e riavvia il gioco", "Conecte os controles e reinicie o jogo", "Подключите геймпады и перезапустите игру", "连接更多手柄后重启游戏", "連接其他手把後重啟遊戲"},
    {"스프라이트 제외", "Except sprites", "Ohne Sprites", "Sin sprites", "Ei spriteille", "Escludi sprite", "Exceto sprites", "Без спрайтов", "不含精灵", "不含精靈"},
    {"게임 관리", "Manage game", "Spiel verwalten", "Gestionar juego", "Hallitse peliä", "Gestisci gioco", "Gerenciar jogo", "Управление игрой", "管理游戏", "管理遊戲"},
    {"표시 이름 변경", "Edit display name", "Anzeigename ändern", "Editar título", "Muuta nimeä", "Modifica titolo", "Alterar título", "Изменить название", "编辑显示名称", "編輯顯示名稱"},
    {"원래 이름 복원", "Restore original name", "Originalnamen verwenden", "Restaurar título", "Palauta nimi", "Ripristina nome", "Restaurar nome", "Вернуть название", "恢复原名", "還原原名"},
    {"게임 파일 삭제", "Delete game file", "Spieldatei löschen", "Eliminar archivo del juego", "Poista pelitiedosto", "Elimina file di gioco", "Excluir arquivo do jogo", "Удалить файл игры", "删除游戏文件", "刪除遊戲檔案"},
    {"실제 파일 이름은 유지됩니다", "The file name stays the same", "Der Dateiname bleibt gleich", "El archivo conserva su nombre", "Tiedostonimi ei muutu", "Il nome del file non cambia", "O nome do arquivo não muda", "Имя файла не изменится", "文件名保持不变", "檔名維持不變"},
    {"삭제하면 복구할 수 없습니다", "This permanently deletes the selected file", "Die Datei wird endgültig gelöscht", "El archivo se borrará definitivamente", "Tiedosto poistetaan pysyvästi", "Il file verrà eliminato definitivamente", "O arquivo será excluído permanentemente", "Файл будет удалён навсегда", "文件将被永久删除", "檔案將永久刪除"},
    {"세이브, 표지, 설정은 유지됩니다", "Saves, covers and settings are kept", "Spielstände, Cover und Einstellungen bleiben", "Se conservan partidas, carátulas y ajustes", "Tallennukset, kannet ja asetukset säilyvät", "Salvataggi, copertine e impostazioni restano", "Salvos, capas e ajustes serão mantidos", "Сохранения, обложки и настройки останутся", "保留存档、封面和设置", "保留存檔、封面及設定"},
    {"파일을 확인할 수 없습니다", "Cannot verify the file", "Datei nicht überprüfbar", "No se pudo verificar el archivo", "Tiedostoa ei voi tarkistaa", "Impossibile verificare il file", "Não foi possível verificar o arquivo", "Не удалось проверить файл", "无法验证文件", "無法驗證檔案"},
    {"삭제하지 못했습니다", "Could not delete file", "Löschen fehlgeschlagen", "No se pudo borrar", "Poisto epäonnistui", "Eliminazione non riuscita", "Falha ao excluir", "Не удалось удалить", "删除失败", "刪除失敗"},
    {"띄어쓰기", "Space", "Leerzeichen", "Espacio", "Väli", "Spazio", "Espaço", "Пробел", "空格", "空格"},
    {"모두 지우기", "Clear", "Leeren", "Vaciar", "Tyhjennä", "Svuota", "Limpar", "Очистить", "清空", "清空"},
    {"이름을 입력하세요", "Enter a name", "Name eingeben", "Introduce un nombre", "Anna nimi", "Inserisci un nome", "Digite um nome", "Введите название", "输入名称", "輸入名稱"},
    {"오른쪽을 선택하고 Y로 삭제", "Select right, then press Y to delete", "Rechts wählen, mit Y löschen", "Elige la derecha y pulsa Y para borrar", "Valitse oikea ja poista painamalla Y", "Scegli a destra e premi Y per eliminare", "Escolha à direita e aperte Y para excluir", "Выберите справа и нажмите Y для удаления", "选择右侧后按 Y 删除", "選擇右側後按 Y 刪除"},
};
const char *ui_text(const char *ko) {
    if (!ko || language == KOREAN) return ko;
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; ++i)
        if (!strcmp(ko, labels[i][KOREAN])) return labels[i][language];
    return ko;
}
