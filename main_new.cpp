/*
 * main_completo.cpp - ESP32 Dashboard Avançado com Slides Gráficos
 * 
 * Sistema de visualização multi-slide com elementos gráficos
 * Otimizado para endpoints do servidor Flask
 * 
 * Features:
 * - Slides dinâmicos baseados no número de notícias
 * - Dados do mar e previsão horária
 * - Gráficos e visualizações interativas
 * - Gestão otimizada de memória
 * - Auto-atualização periódica
 */

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include <NTPClient.h>
#include <WiFiUdp.h>

// ==================== CONFIGURAÇÃO WIFI ====================
const char* ssid = "MEO-0F49A0";
const char* password = "1a4ab91241";

// ==================== TFT DISPLAY ====================
TFT_eSPI tft = TFT_eSPI();
const int SCREEN_WIDTH = 320;
const int SCREEN_HEIGHT = 240;

// ==================== SERVIDOR API ====================
const char* SERVER_BASE = "http://192.168.1.101:5010";
const char* SERVER_ADDRESS = "192.168.1.101";

// Endpoints completos para dados do mar e previsão horária
const char* URL_WEATHER = "http://192.168.1.101:5010/api/weather";
const char* URL_WEATHER_ESP = "http://168.168.1.101:5010/api/esp32/weather";
const char* URL_SENSORS = "http://192.168.1.101:5010/api/esp32/sensors";
const char* URL_SYSTEM = "http://192.168.1.101:5010/api/esp32/system";
const char* URL_NEWS = "http://192.168.1.101:5010/api/esp32/news";
const char* URL_APOD = "http://192.168.1.101:5010/api/apod";

// ==================== JSON BUFFERS ====================
JsonDocument weatherDoc;  // Para dados completos (mar + horária)
JsonDocument sensorsDoc;   // Sensores
JsonDocument systemDoc;    // Sistema
JsonDocument newsDoc;      // Notícias
JsonDocument apodDoc;      // NASA APOD
JsonDocument combinedDoc; // Dados combinados
JsonDocument espWeatherDoc; // Dados de clima simplificados para ESP32  


// ==================== CONTROLE DE SLIDES ====================
int currentSlide = 0;
const int BASE_FIXED_SLIDES = 15;  // Slides fixos (clima, sistema, etc.)
int newsCount = 0;                  // Número de notícias (dinâmico)
int totalSlides = BASE_FIXED_SLIDES; // Total de slides (fixos + notícias)
unsigned long lastSlideChange = 0;
const unsigned long SLIDE_INTERVAL = 8000;  // 8 segundos por slide


// ==================== CONTROLE DE DADOS ====================
unsigned long lastDataFetch = 0;
const unsigned long FETCH_INTERVAL = 120000;  // 2 minutos

bool serverOnline = false;
String lastUpdateTime = "--:--";
unsigned long lastServerCheck = 0;
const unsigned long SERVER_CHECK_INTERVAL = 30000;  // 30 segundos

// Flags de estado
bool weatherOK = false;
bool sensorsOK = false;
bool systemOK = false;
bool newsOK = false;
bool apodOK = false;
bool combinedOK = false;
bool espWeatherOK = false;



// ==================== NTP ====================
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 0, 60000);
String currentTime = "00:00";

// Função para verificar se o servidor está online
bool checkServerOnline() {
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }
    
    HTTPClient http;
    WiFiClient client;
    
    http.begin(client, "http://192.168.1.101:5010/health");
    http.setTimeout(2000);
    
    int httpCode = http.GET();
    http.end();
    
    bool online = (httpCode == 200);
    
    if (online) {
        lastUpdateTime = currentTime; // Atualiza com a hora atual
    }
    
    return online;
}

// ==================== CORES PERSONALIZADAS ====================
#define COLOR_BG_DARK     0x0841  // Fundo escuro azulado
#define COLOR_HEADER_BLUE 0x1C9F  // Azul cabeçalho
#define COLOR_ACCENT      0x07FF  // Ciano
#define COLOR_WARN        0xFD20  // Laranja
#define COLOR_DANGER      0xF800  // Vermelho
#define COLOR_SUCCESS     0x07E0  // Verde
#define COLOR_INFO        0x001F  // Azul escuro
#define COLOR_LIGHT_GRAY  0xC618  // Cinza claro
#define COLOR_DARK_GRAY   0x7BEF  // Cinza escuro
#define COLOR_YELLOW      0xFFE0  // Amarelo
#define COLOR_WHITE      0xFFFF  // Branco
#define COLOR_TRANSPARENT 0x0000  // Transparente
#define COLOR_TFT_BLACK   0x0000  // Preto
#define COLOR_TFT_WHITE   0xFFFF  // Branco
#define COLOR_TFT_DARKGREY 0x39E7  // Cinza escuro TFT
#

// ==================== PROTÓTIPOS DE FUNÇÕES AUXILIARES ====================
int calculateWiFiQuality(int rssi);
uint16_t getSignalColor(int rssi);
void drawWiFiSignalBars(int x, int y, int rssi);
String getStrengthText(int rssi);
void drawAdvancedServiceStatus(int x, int y);
void drawServiceStatusBox(int x, int y, int width, int height, const char* label, bool status);
void drawWiFiIcon(int x, int y, int rssi);
void drawServerIcon(int x, int y, bool online);
bool canCombineData();
bool fetchCombinedData();
bool canCombineData();
void drawSlide_SimpleWeather();
void drawSlide_DataStatus();
void drawSlide_Alerts();
void drawSlide_CompleteSummary();


// ==================== DECLARAÇÕES DE FUNÇÕES ESSENCIAIS ====================
void drawHeader(const char* title, uint16_t color);
void drawFooter();
String cleanText(String text);
void drawServiceStatus(int x, int y);
bool fetchJSON(const char* url, JsonDocument& doc, const char* name);
void drawServiceStatusIndicator(int x, int y, const char* label, bool status);
void drawAlertItem(int x, int y, const char* title, String value, uint16_t color);

// ==================== FUNÇÕES AUXILIARES ====================

// Limpar texto português (remover acentos)
String cleanText(String text) {
    text.replace("á", "a"); text.replace("à", "a"); text.replace("â", "a"); text.replace("ã", "a");
    text.replace("é", "e"); text.replace("ê", "e");
    text.replace("í", "i");
    text.replace("ó", "o"); text.replace("ô", "o"); text.replace("õ", "o");
    text.replace("ú", "u");
    text.replace("ç", "c");
    text.replace("Á", "A"); text.replace("À", "A"); text.replace("Â", "A"); text.replace("Ã", "A");
    text.replace("É", "E"); text.replace("Ê", "E");
    text.replace("Í", "I");
    text.replace("Ó", "O"); text.replace("Ô", "O"); text.replace("Õ", "O");
    text.replace("Ú", "U");
    text.replace("Ç", "C");
    return text;
}

// Desenhar cabeçalho com gradiente
void drawHeader(const char* title, uint16_t color) {
    // Fundo gradiente
    for (int y = 0; y < 30; y++) {
        uint16_t c = tft.color565(
            (color >> 11) * (30 - y) / 30,
            ((color >> 5) & 0x3F) * (30 - y) / 30,
            (color & 0x1F) * (30 - y) / 30
        );
        tft.drawFastHLine(0, y, SCREEN_WIDTH, c);
    }
    
    // Título
    tft.setTextColor(TFT_WHITE, color);
    tft.setTextFont(2);
    tft.setTextSize(1);
    tft.setCursor(8, 8);
    tft.print(title);
    
    // Hora no canto direito
    tft.setTextFont(1);
    int tw = tft.textWidth(currentTime);
    tft.setCursor(SCREEN_WIDTH - tw - 5, 10);
    tft.print(currentTime);
}

// Desenhar rodapé com informações do servidor
void drawFooter() {
    int y = SCREEN_HEIGHT - 15;
    tft.fillRect(0, y, SCREEN_WIDTH, 15, TFT_BLACK);
    
    // Atualizar status
    static unsigned long lastServerStatusCheck = 0;
    if (millis() - lastServerStatusCheck > SERVER_CHECK_INTERVAL) {
        serverOnline = checkServerOnline();
        lastServerStatusCheck = millis();
    }
    
    // Ícone WiFi (barras)
    drawWiFiIcon(5, y + 2, WiFi.RSSI());
    
    // Ícone Servidor (quadrado)
    drawServerIcon(25, y + 2, serverOnline);
    
    // Hora atualização
    tft.setTextFont(1);
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setCursor(45, y + 3);
    tft.print(lastUpdateTime);
    
    // Slide info
    String slideInfo = String(currentSlide + 1) + "/" + String(totalSlides);
    int tw = tft.textWidth(slideInfo);
    tft.setCursor(SCREEN_WIDTH - tw - 5, y + 3);
    tft.print(slideInfo);
}

void drawWiFiIcon(int x, int y, int rssi) {
    int bars = 0;
    if (rssi >= -55) bars = 4;
    else if (rssi >= -65) bars = 3;
    else if (rssi >= -75) bars = 2;
    else if (rssi >= -85) bars = 1;
    
    uint16_t color = WiFi.status() == WL_CONNECTED ? TFT_GREEN : TFT_RED;
    
    for (int i = 0; i < 4; i++) {
        int barHeight = 3 + i * 2;
        if (i < bars) {
            tft.fillRect(x + i * 3, y + 8 - barHeight, 2, barHeight, color);
        } else {
            tft.fillRect(x + i * 3, y + 8 - barHeight, 2, barHeight, TFT_DARKGREY);
        }
    }
}

void drawServerIcon(int x, int y, bool online) {
    uint16_t color = online ? TFT_GREEN : TFT_RED;
    
    // Servidor (retângulo com luz)
    tft.fillRect(x, y, 8, 6, color);
    tft.drawRect(x, y, 8, 6, TFT_WHITE);
    
    // Luz de status
    tft.fillCircle(x + 4, y + 8, 1, online ? TFT_GREEN : TFT_RED);
}

// Desenhar barra de progresso horizontal com cor dinâmica
void drawProgressBar(int x, int y, int width, int height, float percent, bool colorByValue = true) {
    // Borda
    tft.drawRect(x, y, width, height, TFT_DARKGREY);
    
    // Fundo
    tft.fillRect(x + 1, y + 1, width - 2, height - 2, COLOR_BG_DARK);
    
    // Cor baseada no valor
    uint16_t fillColor;
    if (colorByValue) {
        if (percent > 80) fillColor = COLOR_DANGER;
        else if (percent > 60) fillColor = COLOR_WARN;
        else fillColor = COLOR_SUCCESS;
    } else {
        fillColor = COLOR_ACCENT;
    }
    
    // Preenchimento
    int fillWidth = (width - 2) * (percent / 100.0);
    if (fillWidth > 0) {
        tft.fillRect(x + 1, y + 1, fillWidth, height - 2, fillColor);
    }
    
    // Texto percentual
    tft.setTextFont(1);
    tft.setTextColor(TFT_WHITE);
    String pct = String((int)percent) + "%";
    int tw = tft.textWidth(pct);
    tft.setCursor(x + (width - tw) / 2, y + (height - 8) / 2);
    tft.print(pct);
}

// Desenhar gráfico de barras vertical
void drawBarChart(int x, int y, int width, int height, float value, float maxValue, const char* label) {
    // Barra de fundo
    tft.drawRect(x, y, width, height, TFT_DARKGREY);
    tft.fillRect(x + 1, y + 1, width - 2, height - 2, COLOR_BG_DARK);
    
    // Barra de valor
    int barHeight = (height - 2) * (value / maxValue);
    uint16_t color = value > maxValue * 0.8 ? COLOR_DANGER : COLOR_ACCENT;
    tft.fillRect(x + 1, y + height - 1 - barHeight, width - 2, barHeight, color);
    
    // Label
    tft.setTextFont(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    int tw = tft.textWidth(label);
    tft.setCursor(x + (width - tw) / 2, y + height + 2);
    tft.print(label);
}

// Desenhar texto quebrado em múltiplas linhas
void drawWrappedText(int x, int y, int maxWidth, String text, uint8_t font, uint16_t color) {
    tft.setTextFont(font);
    tft.setTextColor(color, TFT_BLACK);
    
    int lineHeight = (font == 1) ? 10 : (font == 2) ? 16 : 20;
    
    while (text.length() > 0) {
        int cut = text.length();
        while (cut > 0 && tft.textWidth(text.substring(0, cut)) > maxWidth) {
            cut--;
        }
        
        if (cut == 0) cut = 1;
        
        int lastSpace = text.substring(0, cut).lastIndexOf(' ');
        if (lastSpace > 0 && cut < text.length()) {
            cut = lastSpace;
        }
        
        String line = text.substring(0, cut);
        tft.setCursor(x, y);
        tft.print(line);
        
        y += lineHeight;
        text = text.substring(cut);
        text.trim();
        
        if (y > SCREEN_HEIGHT - 25) break;
    }
}

// ==================== LIMPEZA DE MEMÓRIA ====================

void cleanupJSON() {
    Serial.println("🧹 Limpeza de memória JSON...");
    
    // Limpar documentos JSON para liberar memória
    weatherDoc.clear();
    sensorsDoc.clear();
    systemDoc.clear();
    newsDoc.clear();
    apodDoc.clear();

    espWeatherDoc.clear();
    
    // Reset dos flags
    weatherOK = false;
    sensorsOK = false;
    systemOK = false;
    newsOK = false;
    apodOK = false;
  
    espWeatherOK = false;

    Serial.printf("Heap após limpeza: %u bytes\n", ESP.getFreeHeap());
}

// Função para fetch com retry
bool fetchJSONWithRetry(const char* url, JsonDocument& doc, const char* name) {
    for (int attempt = 0; attempt < 2; attempt++) {
        if (fetchJSON(url, doc, name)) {
            return true;
        }
        delay(1000);
    }
    return false;
}

// ==================== FETCH DE DADOS ====================

bool fetchJSON(const char* url, JsonDocument& doc, const char* name) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.printf("WiFi offline - skip %s\n", name);
        return false;
    }
    
    HTTPClient http;
    WiFiClient client;
    
    Serial.printf("Fetching %s... ", name);
    http.begin(client, url);
    http.setTimeout(5000);
    
    int httpCode = http.GET();
    
    if (httpCode == HTTP_CODE_OK) {
        DeserializationError error = deserializeJson(doc, http.getStream());
        http.end();
        
        if (error) {
            Serial.printf("JSON parse error: %s\n", error.c_str());
            return false;
        }
        
        Serial.println("OK");
        return true;
    } else {
        Serial.printf("HTTP error: %d\n", httpCode);
        http.end();
        return false;
    }
}

// Sistema de fetch prioritário
void fetchPriorityData() {
    Serial.println("Fetch prioritário de dados...");
    
    // Dados essenciais primeiro
    weatherOK = fetchJSONWithRetry(URL_WEATHER, weatherDoc, "Weather");
    delay(50);
    
    sensorsOK = fetchJSONWithRetry(URL_SENSORS, sensorsDoc, "Sensors");
    delay(50);
    
    // Dados secundários (podem falhar sem problemas)
    systemOK = fetchJSON(URL_SYSTEM, systemDoc, "System");
    delay(50);
    
    // Notícias apenas se houver memória
    if (ESP.getFreeHeap() > 25000) {
        newsOK = fetchJSON(URL_NEWS, newsDoc, "News");
        if (newsOK) {
            newsCount = newsDoc["noticias"].size();
            totalSlides = BASE_FIXED_SLIDES + newsCount;
        }
    }
    delay(50);
    
    // APOD apenas se houver memória suficiente
    if (ESP.getFreeHeap() > 30000) {
        apodOK = fetchJSON(URL_APOD, apodDoc, "APOD");
    }
    
    // Limpeza periódica
    static unsigned long lastCleanup = 0;
    if (millis() - lastCleanup > 300000) { // A cada 5 minutos
        cleanupJSON();
        lastCleanup = millis();
    }
}

// Fetch completo de dados

void fetchAllData() {
    Serial.println("\n=== Fetching data from server ===");
    Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());
    
    // Verificar servidor primeiro
    serverOnline = checkServerOnline();
    
    if (serverOnline) {
        weatherOK = fetchJSON(URL_WEATHER, weatherDoc, "Weather/Marine");
        delay(100);
        
        sensorsOK = fetchJSON(URL_SENSORS, sensorsDoc, "Sensors");
        delay(100);
        
        systemOK = fetchJSON(URL_SYSTEM, systemDoc, "System");
        delay(100);

    

        espWeatherOK = fetchJSON(URL_WEATHER_ESP, espWeatherDoc, "Weather/ESP");
        delay(100);

        newsOK = fetchJSON(URL_NEWS, newsDoc, "News");
        if (newsOK) {
            newsCount = newsDoc["noticias"].size();
            totalSlides = BASE_FIXED_SLIDES + newsCount;
        } else {
            newsCount = 0;
            totalSlides = BASE_FIXED_SLIDES;
        }
        delay(100);
        
        apodOK = fetchJSON(URL_APOD, apodDoc, "APOD");
        
        // Atualizar hora da última atualização bem-sucedida
        lastUpdateTime = currentTime;
    } else {
        Serial.println("Servidor offline - skip fetch");
    }
    
    Serial.printf("Free heap after fetch: %u bytes\n", ESP.getFreeHeap());
    Serial.println("=== Fetch complete ===\n");
}

// ==================== SLIDES ====================

bool canCombineData() {
    return ESP.getFreeHeap() > 15000; // Pelo menos 15KB livres
}

void drawSlide_SimpleWeather() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("CLIMA SIMPLES", TFT_BLUE);
    
    if (!sensorsOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    JsonObject clima = sensorsDoc["clima_atual"];
    JsonObject sensores = sensorsDoc["sensores"];
    
    int y = 50;
    
    // Temperatura
    tft.setTextFont(4);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setCursor(50, y);
    tft.print(String(clima["temperatura_ext"].as<float>(), 1));
    tft.print("C");
    y += 40;
    
    // Condição
    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(30, y);
    tft.print(cleanText(clima["condicao_texto"].as<String>()));
    
    drawFooter();
}

// SLIDE 0: Clima Atual com Dados de Múltiplas Fontes
void drawSlide_WeatherCurrent() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("CLIMA COMPLETO", TFT_BLUE);
    
    // Verificar quais dados estão disponíveis
    bool hasSensors = sensorsOK;
    bool hasWeather = weatherOK;
    bool hasMarine = weatherOK; // Os dados marítimos vêm do mesmo endpoint weather
    
    if (!hasSensors && !hasWeather) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    int y = 45;
    
    // DADOS PRINCIPAIS (do endpoint /api/sensors)
    if (hasSensors) {
        JsonObject clima = sensorsDoc["clima_atual"];
        JsonObject sensores = sensorsDoc["sensores"];
        JsonObject espWeather = espWeatherDoc["weather"];

        
        // Temperaturas
        tft.setTextFont(2);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y);
        tft.print("Temp: ");
        
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.print(String(clima["temperatura_ext"].as<float>(), 1));
        tft.print("C");
        
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.print(" / ");
        
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.print(String(sensores["sensor_temp"].as<float>(), 1));
        tft.print("C");
        y += 20;
        
        // Vento e Direção
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y);
        tft.print("Vento: ");
        tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
        tft.print(String(clima["vento_kph"].as<float>(), 1));
        tft.print("km/h ");
        tft.print(clima["vento_direcao"].as<String>());
        y += 15;
    }
    
    // DADOS MARÍTIMOS E ASTRONÔMICOS (do endpoint /api/weather)
    if (hasWeather) {
        JsonObject mar = weatherDoc["mar_atual"];
        JsonArray previsoes = weatherDoc["previsoes_3d"];
        
        // Fase Lunar
        if (mar.containsKey("fase_lunar")) {
            tft.setTextColor(TFT_WHITE, TFT_BLACK);
            tft.setCursor(10, y);
            tft.print("Lua: ");
            tft.setTextColor(TFT_CYAN, TFT_BLACK);
            tft.print(mar["fase_lunar"].as<String>());
            y += 15;
        }
        
        // Nascer/Pôr do Sol (da previsão de 3 dias)
        if (previsoes.size() > 0) {
            JsonObject hoje = previsoes[0];
            if (hoje.containsKey("sunrise") && hoje.containsKey("sunset")) {
                tft.setTextColor(TFT_WHITE, TFT_BLACK);
                tft.setCursor(10, y);
                tft.print("Sol: ");
                tft.setTextColor(TFT_YELLOW, TFT_BLACK);
                tft.print(hoje["sunrise"].as<String>());
                tft.print(" - ");
                tft.print(hoje["sunset"].as<String>());
                y += 15;
            }
        }
        
        // Condições Marítimas
        if (mar.containsKey("altura_onda_m")) {
            tft.setTextColor(TFT_WHITE, TFT_BLACK);
            tft.setCursor(10, y);
            tft.print("Ondas: ");
            tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
            tft.print(String(mar["altura_onda_m"].as<float>(), 1));
            tft.print("m ");
            tft.print(String(mar["periodo_onda_s"].as<float>(), 0));
            tft.print("s");
            y += 15;
        }
    }
    
    // DADOS DO SISTEMA (do endpoint /api/esp32/system)
    if (systemOK) {
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y);
        tft.print("Sistema: ");
        tft.setTextColor(systemDoc["cpu"].as<float>() > 80 ? COLOR_WARN : TFT_GREEN, TFT_BLACK);
        tft.print(String(systemDoc["cpu"].as<float>(), 0));
        tft.print("% CPU");
        y += 15;
    }
    
    drawFooter();
}

// SLIDE 1: Previsão 3 Dias
void drawSlide_Forecast3Days() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("PREVISAO 3 DIAS", TFT_CYAN);
    
    if (!weatherOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    JsonArray previsoes = weatherDoc["previsoes_3d"];
    
    int y = 45;
    int barWidth = 20;
    int barHeight = 50;
    int spacing = 5;
    
    for (int i = 0; i < min(3, (int)previsoes.size()); i++) {
        JsonObject dia = previsoes[i];
        
        String diaSemana = dia["dia_semana"].as<String>();
        int tempMax = dia["temp_max_c"].as<int>();
        int tempMin = dia["temp_min_c"].as<int>();
        int chuva = dia["prob_chuva_percent"].as<int>();
        
        int x = 20 + i * (barWidth + spacing + 50);
        
        // Dia da semana
        tft.setTextFont(2);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        int tw = tft.textWidth(diaSemana.substring(0, 3));
        tft.setCursor(x + (barWidth - tw) / 2, y);
        tft.print(diaSemana.substring(0, 3));
        
        // Gráfico de temperatura
        int yBar = y + 25;
        drawBarChart(x, yBar, barWidth, barHeight, tempMax, 40, "");
        
        // Temperaturas
        tft.setTextFont(1);
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        String temps = String(tempMax) + "/" + String(tempMin);
        tw = tft.textWidth(temps);
        tft.setCursor(x + (barWidth - tw) / 2, yBar + barHeight + 12);
        tft.print(temps);
        
        // Probabilidade de chuva
        tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
        String rain = String(chuva) + "%";
        tw = tft.textWidth(rain);
        tft.setCursor(x + (barWidth - tw) / 2, yBar + barHeight + 22);
        tft.print(rain);
    }
    
    drawFooter();
}

// SLIDE 2: Previsão Horária
void drawSlide_ForecastHourly() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("PREVISAO PROX. HORAS", TFT_CYAN);

    if (!weatherOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }

    JsonArray previsaoHoraria = weatherDoc["horaria_8h"];
    int y = 50;
    tft.setTextFont(1);

    for (int i = 0; i < min(5, (int)previsaoHoraria.size()); i++) {
        JsonObject hora = previsaoHoraria[i];
        String tempo = hora["time"].as<String>().substring(11, 16);
        float temp = hora["temp_c"].as<float>();
        int chuva = hora["chance_of_rain"].as<int>(); 
        String cond = cleanText(hora["condicao_texto"].as<String>());

        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y);
        tft.print(tempo);

        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.setCursor(60, y);
        tft.print(String(temp, 1) + "C");

        tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
        tft.setCursor(120, y);
        tft.print(String(chuva) + "% chuva");

        tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        tft.setCursor(200, y);
        tft.print(cond.substring(0, 15));
        
        y += 32;
    }
    
    drawFooter();
}

// SLIDE 3: Condições Marítimas
void drawSlide_MarineConditions() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("CONDICOES MARITIMAS", 0x035F); // Azul Marinho

    if (!weatherOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }

    JsonObject mar = weatherDoc["mar_atual"];
    int y = 50;

    float alturaOnda = mar["altura_onda_m"].as<float>();
    float periodoOnda = mar["periodo_onda_s"].as<float>();
    float tempAgua = mar["temperatura_agua_c"].as<float>();
    String faseLua = cleanText(mar["fase_lunar"].as<String>());

    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);

    // Altura da Onda
    tft.setCursor(10, y);
    tft.print("Ondas:");
    tft.setCursor(200, y);
    tft.print(String(alturaOnda, 1) + " m");
    y += 30;

    // Período da Onda
    tft.setCursor(10, y);
    tft.print("Periodo:");
    tft.setCursor(200, y);
    tft.print(String(periodoOnda, 1) + " s");
    y += 30;

    // Temperatura da Água
    tft.setCursor(10, y);
    tft.print("Temp. Agua:");
    tft.setCursor(200, y);
    tft.print(String(tempAgua, 1) + " C");
    y += 30;

    // Fase Lunar
    tft.setCursor(10, y);
    tft.print("Fase Lunar:");
    y += 25;
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print(faseLua);

    drawFooter();
}

// SLIDE 4: Sensores Interior
void drawSlide_SensorsIndoor() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("SENSORES INTERIOR", TFT_GREEN);
    
    if (!sensorsOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    JsonObject sensores = sensorsDoc["sensores"];
    
    float temp = sensores["sensor_temp"].as<float>();
    float hum = sensores["sensor_hum"].as<float>();
    float press = sensores["sensor_press"].as<float>();
    
    int y = 50;
    
    // Temperatura
    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("Temperatura:");
    tft.setTextFont(4);
    tft.setCursor(180, y - 5);
    tft.print(String(temp, 1));
    tft.setTextFont(2);
    tft.print(" C");
    y += 35;
    
    drawProgressBar(10, y, 300, 18, (temp + 10) / 50 * 100, false);
    y += 30;
    
    // Humidade
    tft.setTextFont(2);
    tft.setCursor(10, y);
    tft.print("Humidade:");
    tft.setTextFont(4);
    tft.setCursor(180, y - 5);
    tft.print(String((int)hum));
    tft.setTextFont(2);
    tft.print(" %");
    y += 35;
    
    drawProgressBar(10, y, 300, 18, hum, false);
    y += 30;
    
    // Pressão
    tft.setTextFont(2);
    tft.setCursor(10, y);
    tft.print("Pressao:");
    tft.setCursor(180, y);
    tft.print(String((int)press));
    tft.print(" hPa");
    
    drawFooter();
}

// SLIDE 5: Sistema - Visão Geral
void drawSlide_SystemOverview() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("SISTEMA", TFT_PURPLE);
    
    if (!systemOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    float cpu = systemDoc["cpu"].as<float>();
    float ram = systemDoc["memoria"].as<float>();
    float disco = systemDoc["disco"].as<float>();
    String hostname = systemDoc["hostname"].as<String>();
    
    int y = 45;
    
    // Hostname
    tft.setTextFont(1);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("Host: ");
    tft.print(hostname);
    y += 20;
    
    // CPU
    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("CPU");
    y += 20;
    drawProgressBar(10, y, 300, 20, cpu, true);
    y += 30;
    
    // RAM
    tft.setCursor(10, y);
    tft.print("RAM");
    y += 20;
    drawProgressBar(10, y, 300, 20, ram, true);
    y += 30;
    
    // Disco
    tft.setCursor(10, y);
    tft.print("DISCO");
    y += 20;
    drawProgressBar(10, y, 300, 20, disco, true);
    
    drawFooter();
}

// SLIDE 6: Comparação Temperatura Int/Ext
void drawSlide_TempComparison() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("TEMPERATURA INT/EXT", TFT_ORANGE);
    
    if (!weatherOK || !sensorsOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    float tempExt = weatherDoc["clima_atual"]["temperatura_ext"].as<float>();
    float tempInt = sensorsDoc["sensores"]["sensor_temp"].as<float>();
    
    int y = 60;
    int barHeight = 120;
    
    // Gráfico comparativo
    int x1 = 60;
    int x2 = 180;
    
    // Exterior
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    int tw = tft.textWidth("Exterior");
    tft.setCursor(x1 - tw / 2, y - 20);
    tft.print("Exterior");
    
    drawBarChart(x1 - 25, y, 50, barHeight, tempExt + 10, 50, "");
    
    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    String t1 = String(tempExt, 1) + "C";
    tw = tft.textWidth(t1);
    tft.setCursor(x1 - tw / 2, y + barHeight + 15);
    tft.print(t1);
    
    // Interior
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tw = tft.textWidth("Interior");
    tft.setCursor(x2 - tw / 2, y - 20);
    tft.print("Interior");
    
    drawBarChart(x2 - 25, y, 50, barHeight, tempInt + 10, 50, "");
    
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    String t2 = String(tempInt, 1) + "C";
    tw = tft.textWidth(t2);
    tft.setCursor(x2 - tw / 2, y + barHeight + 15);
    tft.print(t2);
    
    // Diferença
    float diff = abs(tempInt - tempExt);
    tft.setTextFont(1);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    String diffStr = "Diferenca: " + String(diff, 1) + " C";
    tw = tft.textWidth(diffStr);
    tft.setCursor((SCREEN_WIDTH - tw) / 2, SCREEN_HEIGHT - 35);
    tft.print(diffStr);
    
    drawFooter();
}

// SLIDE 7: Gráfico de Humidades
void drawSlide_HumidityChart() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("HUMIDADE INT/EXT", TFT_CYAN);
    
    if (!weatherOK || !sensorsOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    int humExt = weatherDoc["clima_atual"]["humidade_percent"].as<int>();
    float humInt = sensorsDoc["sensores"]["sensor_hum"].as<float>();
    
    int y = 60;
    int barHeight = 120;
    
    // Gráfico comparativo
    int x1 = 60;
    int x2 = 180;
    
    // Exterior
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    int tw = tft.textWidth("Exterior");
    tft.setCursor(x1 - tw / 2, y - 20);
    tft.print("Exterior");
    
    drawBarChart(x1 - 25, y, 50, barHeight, humExt, 100, "");
    
    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    String h1 = String(humExt) + "%";
    tw = tft.textWidth(h1);
    tft.setCursor(x1 - tw / 2, y + barHeight + 15);
    tft.print(h1);
    
    // Interior
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tw = tft.textWidth("Interior");
    tft.setCursor(x2 - tw / 2, y - 20);
    tft.print("Interior");
    
    drawBarChart(x2 - 25, y, 50, barHeight, humInt, 100, "");
    
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    String h2 = String((int)humInt) + "%";
    tw = tft.textWidth(h2);
    tft.setCursor(x2 - tw / 2, y + barHeight + 15);
    tft.print(h2);
    
    drawFooter();
}

// SLIDE 8: Dashboard Resumo
void drawSlide_Dashboard() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("DASHBOARD GERAL", TFT_MAGENTA);
    
    int y = 40;
    int colWidth = 150;
    
    // Coluna 1: Clima
    tft.setTextFont(1);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("CLIMA");
    
    if (weatherOK) {
        float temp = weatherDoc["clima_atual"]["temperatura_ext"].as<float>();
        int hum = weatherDoc["clima_atual"]["humidade_percent"].as<int>();
        
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y + 12);
        tft.print("Temp: ");
        tft.print(String(temp, 1));
        tft.print("C");
        
        tft.setCursor(10, y + 24);
        tft.print("Hum: ");
        tft.print(String(hum));
        tft.print("%");
    } else {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, y + 12);
        tft.print("N/A");
    }
    
    // Coluna 2: Sistema
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(colWidth + 10, y);
    tft.print("SISTEMA");
    
    if (systemOK) {
        float cpu = systemDoc["cpu"].as<float>();
        float ram = systemDoc["memoria"].as<float>();
        
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(colWidth + 10, y + 12);
        tft.print("CPU: ");
        tft.print(String((int)cpu));
        tft.print("%");
        
        tft.setCursor(colWidth + 10, y + 24);
        tft.print("RAM: ");
        tft.print(String((int)ram));
        tft.print("%");
    } else {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(colWidth + 10, y + 12);
        tft.print("N/A");
    }
    
    y += 50;
    
    // Sensores
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("SENSORES");
    
    if (sensorsOK) {
        float temp = sensorsDoc["sensores"]["sensor_temp"].as<float>();
        float press = sensorsDoc["sensores"]["sensor_press"].as<float>();
        
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y + 12);
        tft.print("Temp: ");
        tft.print(String(temp, 1));
        tft.print("C");
        
        tft.setCursor(10, y + 24);
        tft.print("Press: ");
        tft.print(String((int)press));
        tft.print("hPa");
    } else {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, y + 12);
        tft.print("N/A");
    }
    
    // Notícias
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(colWidth + 10, y);
    tft.print("NOTICIAS");
    
    if (newsOK) {
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(colWidth + 10, y + 12);
        tft.print("Total: ");
        tft.print(String(newsCount));
    } else {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(colWidth + 10, y + 12);
        tft.print("N/A");
    }
    
    y += 50;
    
    // Gráfico de barras mini - recursos
    if (systemOK) {
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y);
        tft.print("RECURSOS DO SISTEMA");
        y += 15;
        
        float cpu = systemDoc["cpu"].as<float>();
        float ram = systemDoc["memoria"].as<float>();
        float disco = systemDoc["disco"].as<float>();
        
        drawProgressBar(10, y, 90, 12, cpu, true);
        drawProgressBar(110, y, 90, 12, ram, true);
        drawProgressBar(210, y, 90, 12, disco, true);
        
        y += 15;
        tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
        tft.setCursor(30, y);
        tft.print("CPU");
        tft.setCursor(130, y);
        tft.print("RAM");
        tft.setCursor(225, y);
        tft.print("DISK");
    }
    
    drawFooter();
}


// SLIDE 9: Status Rede Avançado
void drawSlide_ConnectionStatus() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("STATUS REDE AVANCADO", TFT_NAVY);
    
    int y = 40;
    
    // ========== SEÇÃO WI-FI DETALHADA ==========
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("CONEXAO WI-FI");
    y += 20;
    
    if (WiFi.status() == WL_CONNECTED) {
        // Coluna 1: Informações básicas
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        
        tft.setCursor(10, y);
        tft.print("Rede: ");
        tft.print(WiFi.SSID());
        
        tft.setCursor(10, y + 12);
        tft.print("IP: ");
        tft.print(WiFi.localIP().toString());
        
        tft.setCursor(10, y + 24);
        tft.print("Gateway: ");
        tft.print(WiFi.gatewayIP().toString());
        
        // Coluna 2: Estatísticas de sinal
        tft.setCursor(160, y);
        tft.print("RSSI: ");
        tft.print(WiFi.RSSI());
        tft.print(" dBm");
        
        // Qualidade do sinal
        int rssi = WiFi.RSSI();
        int quality = calculateWiFiQuality(rssi);
        uint16_t signalColor = getSignalColor(rssi);
        
        tft.setCursor(160, y + 12);
        tft.print("Qualidade: ");
        tft.setTextColor(signalColor, TFT_BLACK);
        tft.print(String(quality) + "%");
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        
        y += 36;
        
        // Barras de sinal WiFi (coloridas)
        tft.setCursor(10, y);
        tft.print("Intensidade:");
        drawWiFiSignalBars(90, y, rssi);
        y += 25;
        
        // Barra de progresso da qualidade
        drawProgressBar(10, y, 300, 16, quality, false);
        y += 25;
        
    } else {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, y);
        tft.print("WI-FI DESCONECTADO");
        y += 30;
    }
    
    // ========== SEÇÃO ESTATÍSTICAS ESP32 ==========
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("ESTATISTICAS ESP32");
    y += 20;
    
    // Memória e uptime
    tft.setTextFont(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    
    tft.setCursor(10, y);
    tft.print("Heap Livre: ");
    tft.print(ESP.getFreeHeap() / 1024);
    tft.print(" KB");
    
    tft.setCursor(160, y);
    tft.print("Uptime: ");
    unsigned long uptime = millis() / 1000;
    int hours = uptime / 3600;
    int minutes = (uptime % 3600) / 60;
    tft.print(String(hours) + "h" + String(minutes) + "m");
    y += 12;
    
    tft.setCursor(10, y);
    tft.print("CPU: ");
    tft.print(ESP.getCpuFreqMHz());
    tft.print(" MHz");
    y += 20;
    
    // ========== SEÇÃO STATUS SERVIÇOS ==========
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("SERVICOS API");
    y += 20;
    
    drawAdvancedServiceStatus(10, y);
    
    drawFooter();
}

// ==================== FUNÇÕES AUXILIARES DE STATUS E NOTÍCIAS ====================

// Calcula a qualidade do WiFi baseada no RSSI
int calculateWiFiQuality(int rssi) {
    if (rssi <= -100) return 0;
    else if (rssi >= -50) return 100;
    else return 2 * (rssi + 100);
}

// Retorna uma cor baseada no RSSI
uint16_t getSignalColor(int rssi) {
    if (rssi >= -60) return TFT_GREEN;
    else if (rssi >= -75) return TFT_YELLOW;
    else return TFT_RED;
}

// Desenha barras de sinal WiFi
void drawWiFiSignalBars(int x, int y, int rssi) {
    int bars = 0;
    if (rssi >= -60) bars = 4;
    else if (rssi >= -70) bars = 3;
    else if (rssi >= -80) bars = 2;
    else if (rssi >= -90) bars = 1;
    else bars = 0;
    for (int i = 0; i < 4; i++) {
        uint16_t color = (i < bars) ? getSignalColor(rssi) : TFT_DARKGREY;
        tft.fillRect(x + i*10, y + (3-i)*6, 8, (i+1)*6, color);
    }
    tft.setTextFont(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(x + 45, y + 8);
    tft.print(getStrengthText(rssi));
}

// Texto descritivo da força do sinal
String getStrengthText(int rssi) {
    if (rssi >= -60) return "Excelente";
    else if (rssi >= -75) return "Bom";
    else if (rssi >= -85) return "Regular";
    else return "Fraco";
}

// Desenha status avançado dos serviços
void drawAdvancedServiceStatus(int x, int y) {
    int boxWidth = 60;
    int boxHeight = 25;
    int spacing = 5;
    drawServiceStatusBox(x, y, boxWidth, boxHeight, "CLIMA", weatherOK);
    drawServiceStatusBox(x + boxWidth + spacing, y, boxWidth, boxHeight, "SENSORES", sensorsOK);
    drawServiceStatusBox(x + 2*(boxWidth + spacing), y, boxWidth, boxHeight, "SISTEMA", systemOK);
    drawServiceStatusBox(x + 3*(boxWidth + spacing), y, boxWidth, boxHeight, "NOTICIAS", newsOK);
    drawServiceStatusBox(x, y + boxHeight + 5, boxWidth, boxHeight, "NASA", apodOK);
    bool serverOnline = checkServerOnline();
    drawServiceStatusBox(x + boxWidth + spacing, y + boxHeight + 5, boxWidth * 2 + spacing, boxHeight, "SERVIDOR", serverOnline);
}

// Desenha uma caixa de status de serviço
void drawServiceStatusBox(int x, int y, int width, int height, const char* label, bool status) {
    uint16_t color = status ? TFT_GREEN : TFT_RED;
    tft.fillRoundRect(x, y, width, height, 3, color);
    tft.drawRoundRect(x, y, width, height, 3, TFT_WHITE);
    tft.setTextFont(1);
    tft.setTextColor(TFT_WHITE, color);
    int textWidth = tft.textWidth(label);
    int textX = x + (width - textWidth) / 2;
    int textY = y + (height - 8) / 2;
    tft.setCursor(textX, textY);
    tft.print(label);
}

// SLIDE 10: Info do Sistema ESP32
void drawSlide_ESP32Info() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("ESP32 INFO", TFT_GOLD);
    
    int y = 45;
    
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("SISTEMA ESP32");
    y += 25;
    
    tft.setTextFont(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    
    // Chip ID
    tft.setCursor(10, y);
    tft.print("Chip ID: ");
    tft.print(String((uint32_t)ESP.getEfuseMac(), HEX));
    y += 15;
    
    // Free Heap
    tft.setCursor(10, y);
    tft.print("Free Heap: ");
    tft.print(String(ESP.getFreeHeap()));
    tft.print(" bytes");
    y += 15;
    
    // Heap Size
    tft.setCursor(10, y);
    tft.print("Heap Size: ");
    tft.print(String(ESP.getHeapSize()));
    tft.print(" bytes");
    y += 15;
    
    // CPU Freq
    tft.setCursor(10, y);
    tft.print("CPU Freq: ");
    tft.print(String(ESP.getCpuFreqMHz()));
    tft.print(" MHz");
    y += 20;
    
    // Memória em uso
    uint32_t heapUsed = ESP.getHeapSize() - ESP.getFreeHeap();
    float heapPercent = (float)heapUsed / ESP.getHeapSize() * 100;
    
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("MEMORIA");
    y += 20;
    
    drawProgressBar(10, y, 300, 20, heapPercent, true);
    y += 25;
    
    tft.setTextFont(1);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    String mem = String(heapUsed / 1024) + " KB / " + String(ESP.getHeapSize() / 1024) + " KB";
    int tw = tft.textWidth(mem);
    tft.setCursor((SCREEN_WIDTH - tw) / 2, y);
    tft.print(mem);
    
    y += 20;
    
    // Uptime
    tft.setTextFont(2);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("UPTIME");
    y += 20;
    
    unsigned long uptime = millis() / 1000;
    int hours = uptime / 3600;
    int minutes = (uptime % 3600) / 60;
    int seconds = uptime % 60;
    
    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    String uptimeStr = String(hours) + "h " + String(minutes) + "m " + String(seconds) + "s";
    tw = tft.textWidth(uptimeStr);
    tft.setCursor((SCREEN_WIDTH - tw) / 2, y);
    tft.print(uptimeStr);
    
    drawFooter();
}

// SLIDE 11: NASA APOD
void drawSlide_APOD() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("NASA APOD", TFT_DARKGREY);
    
    if (!apodOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    JsonObject apod = apodDoc["nasa_apod"];
    
    String titulo = cleanText(apod["titulo"].as<String>());
    String explicacao = cleanText(apod["explicacao"].as<String>());
    String data = apod["data"].as<String>();
    
    int y = 40;
    
    // Data
    tft.setTextFont(1);
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print(data);
    y += 15;
    
    // Título
    tft.setTextFont(2);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    drawWrappedText(10, y, SCREEN_WIDTH - 20, titulo, 2, TFT_YELLOW);
    y += ((titulo.length() / 30) + 1) * 16 + 10;
    
    // Explicação
    tft.setTextFont(1);
    drawWrappedText(10, y, SCREEN_WIDTH - 20, explicacao.substring(0, 400), 1, TFT_LIGHTGREY);
    
    drawFooter();
}

// SLIDE 12: Status dos Dados e Conexão
void drawSlide_DataStatus() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("STATUS DOS DADOS", TFT_PURPLE);
    
    int y = 45;
    
    // Status dos serviços
    tft.setTextFont(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("SERVICOS API:");
    y += 25;
    
    // Linha 1
    drawServiceStatusIndicator(10, y, "Clima", weatherOK);
    drawServiceStatusIndicator(100, y, "Sensores", sensorsOK);
    drawServiceStatusIndicator(190, y, "Sistema", systemOK);
    y += 30;
    
    // Linha 2
    drawServiceStatusIndicator(10, y, "Noticias", newsOK);
    drawServiceStatusIndicator(100, y, "NASA", apodOK);
    drawServiceStatusIndicator(190, y, "Servidor", checkServerOnline());
    y += 40;
    
    // Estatísticas de atualização
    tft.setTextFont(1);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print("Ultima atualizacao: ");
    
    unsigned long lastUpdate = (millis() - lastDataFetch) / 1000;
    int minutes = lastUpdate / 60;
    int seconds = lastUpdate % 60;
    tft.printf("%02d:%02d", minutes, seconds);
    y += 15;
    
    // Próxima atualização
    tft.setCursor(10, y);
    tft.print("Proxima em: ");
    
    unsigned long nextUpdate = (FETCH_INTERVAL - (millis() - lastDataFetch)) / 1000;
    minutes = nextUpdate / 60;
    seconds = nextUpdate % 60;
    tft.printf("%02d:%02d", minutes, seconds);
    y += 25;
    
    // Estatísticas de memória
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.printf("Heap livre: %d KB", ESP.getFreeHeap() / 1024);
    y += 12;
    
    tft.setCursor(10, y);
    tft.printf("Noticias: %d/%d", newsCount, totalSlides - BASE_FIXED_SLIDES);
    
    drawFooter();
}

void drawServiceStatusIndicator(int x, int y, const char* label, bool status) {
    // LED indicador
    tft.fillCircle(x + 5, y + 5, 4, status ? TFT_GREEN : TFT_RED);
    tft.drawCircle(x + 5, y + 5, 4, TFT_WHITE);
    
    // Label
    tft.setTextFont(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(x + 12, y);
    tft.print(label);
}

// SLIDE 13: Alertas e Status Crítico
void drawSlide_Alerts() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("ALERTAS E STATUS", COLOR_WARN);
    
    int y = 45;
    bool hasAlerts = false;
    
    // Verificar condições críticas
    if (weatherOK) {
        float tempExt = weatherDoc["clima_atual"]["temperatura_ext"].as<float>();
        int uvIndex = weatherDoc["clima_atual"]["uv_index"].as<int>();
        
        if (tempExt > 35.0) {
            drawAlertItem(10, y, "ALTA TEMPERATURA", String(tempExt, 1) + "C", COLOR_DANGER);
            y += 25;
            hasAlerts = true;
        }
        
        if (uvIndex > 8) {
            drawAlertItem(10, y, "UV ELEVADO", "Indice: " + String(uvIndex), COLOR_WARN);
            y += 25;
            hasAlerts = true;
        }
    }
    
    if (sensorsOK) {
        float tempInt = sensorsDoc["sensores"]["sensor_temp"].as<float>();
        float humInt = sensorsDoc["sensores"]["sensor_hum"].as<float>();
        
        if (tempInt > 30.0) {
            drawAlertItem(10, y, "QUENTE INTERIOR", String(tempInt, 1) + "C", COLOR_WARN);
            y += 25;
            hasAlerts = true;
        }
        
        if (humInt > 80.0) {
            drawAlertItem(10, y, "ALTA HUMIDADE", String(humInt, 1) + "%", COLOR_ACCENT);
            y += 25;
            hasAlerts = true;
        }
    }
    
    if (systemOK) {
        float cpu = systemDoc["cpu"].as<float>();
        float ram = systemDoc["memoria"].as<float>();
        
        if (cpu > 80.0) {
            drawAlertItem(10, y, "CPU ELEVADO", String(cpu, 0) + "%", COLOR_WARN);
            y += 25;
            hasAlerts = true;
        }
        
        if (ram > 90.0) {
            drawAlertItem(10, y, "RAM CRITICA", String(ram, 0) + "%", COLOR_DANGER);
            y += 25;
            hasAlerts = true;
        }
    }
    
    if (!hasAlerts) {
        tft.setTextFont(2);
        tft.setTextColor(COLOR_SUCCESS, TFT_BLACK);
        tft.setCursor(50, 100);
        tft.print("SEM ALERTAS");
        tft.setTextFont(1);
        tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        tft.setCursor(40, 130);
        tft.print("Todos os sistemas OK");
    }
    
    drawFooter();
}

void drawAlertItem(int x, int y, const char* title, String value, uint16_t color) {
    tft.setTextFont(1);
    tft.setTextColor(color, TFT_BLACK);
    tft.setCursor(x, y);
    tft.print("⚠ ");
    tft.print(title);
    
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(x + 120, y);
    tft.print(value);
}

// SLIDE 13: Resumo Completo com Dados de Todos os Endpoints
void drawSlide_CompleteSummary() {
    tft.fillScreen(TFT_BLACK);
    drawHeader("RESUMO COMPLETO", TFT_PURPLE);
    
    int y = 45;
    int col1 = 10;
    int col2 = 160;
    
    // COLUNA 1: CLIMA E SENSORES
    if (sensorsOK) {
        JsonObject clima = sensorsDoc["clima_atual"];
        JsonObject sensores = sensorsDoc["sensores"];
        
        tft.setTextFont(2);
        tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
        tft.setCursor(col1, y);
        tft.print("CLIMA");
        y += 20;
        
        // Temperaturas
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(col1, y);
        tft.print("Temp: ");
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.print(String(clima["temperatura_ext"].as<float>(), 1));
        tft.print("C");
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.print(" | ");
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.print(String(sensores["sensor_temp"].as<float>(), 1));
        tft.print("C");
        y += 12;
        
        // Vento
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(col1, y);
        tft.print("Vento: ");
        tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
        tft.print(String(clima["vento_kph"].as<float>(), 1));
        tft.print("km/h ");
        tft.print(clima["vento_direcao"].as<String>());
        y += 12;
        
        // Pressão
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(col1, y);
        tft.print("Pressao: ");
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.print(String(sensores["sensor_press"].as<float>(), 1));
        tft.print("hPa");
        y += 20;
    }
    
    // COLUNA 2: ASTRONOMIA E MAR
    if (weatherOK) {
        JsonObject mar = weatherDoc["mar_atual"];
        JsonArray previsoes = weatherDoc["previsoes_3d"];
        
        tft.setTextFont(2);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.setCursor(col2, 45);
        tft.print("ASTRONOMIA");
        
        int y_astro = 65;
        
        // Fase Lunar
        if (mar.containsKey("fase_lunar")) {
            tft.setTextFont(1);
            tft.setTextColor(TFT_WHITE, TFT_BLACK);
            tft.setCursor(col2, y_astro);
            tft.print("Lua: ");
            tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
            tft.print(mar["fase_lunar"].as<String>());
            y_astro += 12;
        }
        
        // Nascer/Pôr do Sol
        if (previsoes.size() > 0) {
            JsonObject hoje = previsoes[0];
            tft.setTextColor(TFT_WHITE, TFT_BLACK);
            tft.setCursor(col2, y_astro);
            tft.print("Sol: ");
            tft.setTextColor(TFT_YELLOW, TFT_BLACK);
            
            String sunrise = hoje["sunrise"].as<String>();
            String sunset = hoje["sunset"].as<String>();
            // Formatar para formato mais curto se necessário
            if (sunrise.length() > 5) sunrise = sunrise.substring(0, 5);
            if (sunset.length() > 5) sunset = sunset.substring(0, 5);
            
            tft.print(sunrise);
            tft.print("-");
            tft.print(sunset);
            y_astro += 12;
        }
        
        // Ondas
        if (mar.containsKey("altura_onda_m")) {
            tft.setTextColor(TFT_WHITE, TFT_BLACK);
            tft.setCursor(col2, y_astro);
            tft.print("Ondas: ");
            tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
            tft.print(String(mar["altura_onda_m"].as<float>(), 1));
            tft.print("m");
            y_astro += 12;
        }
    }
    
    // LINHA INFERIOR: SISTEMA E STATUS
    y = 140;
    
    // Sistema
    if (systemOK) {
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(col1, y);
        tft.print("Sistema: ");
        
        float cpu = systemDoc["cpu"].as<float>();
        uint16_t cpuColor = cpu > 80 ? COLOR_DANGER : cpu > 60 ? COLOR_WARN : TFT_GREEN;
        
        tft.setTextColor(cpuColor, TFT_BLACK);
        tft.print(String(cpu, 0));
        tft.print("% CPU");
    }
    
    // Notícias (se disponíveis)
    if (newsOK) {
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(col2, y);
        tft.print("Noticias: ");
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.print(String(newsDoc["noticias"].size()));
    }
    
    drawFooter();
}


// SLIDE 14+: Notícias (dinâmico e multi-página)
void drawSlide_NewsSingle(int newsIndex) {
    tft.fillScreen(TFT_BLACK);
    String headerTitle = "NOTICIA (" + String(newsIndex + 1) + "/" + String(newsCount) + ")";
    drawHeader(headerTitle.c_str(), TFT_RED);
    
    if (!newsOK) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Dados indisponiveis");
        drawFooter();
        return;
    }
    
    JsonArray noticias = newsDoc["noticias"];
    
    if (newsIndex >= newsCount) {
        tft.setTextFont(2);
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.setCursor(10, 60);
        tft.print("Sem mais noticias");
        drawFooter();
        return;
    }
    
    JsonObject noticia = noticias[newsIndex];
    
    String fonte = cleanText(noticia["fonte"].as<String>());
    String titulo = cleanText(noticia["titulo"].as<String>());
    String corpo = cleanText(noticia["corpo"].as<String>());
    String data = noticia["data"].as<String>();
    
    int y = 40;
    int availableHeight = SCREEN_HEIGHT - 30 - 15 - 20; // Header - Footer - Margins
    
    // Fonte
    tft.setTextFont(1);
    tft.setTextColor(COLOR_ACCENT, TFT_BLACK);
    tft.setCursor(10, y);
    tft.print(fonte);
    
    // Data
    int tw = tft.textWidth(data);
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setCursor(SCREEN_WIDTH - tw - 10, y);
    tft.print(data);
    y += 15;
    
    // Título COMPLETO (Fonte 1 para caber tudo)
    tft.setTextFont(1);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    
    // Desenhar título com quebra de linha
    int maxWidth = SCREEN_WIDTH - 20;
    int lineHeight = 10;
    String remainingTitle = titulo;
    
    while (remainingTitle.length() > 0 && y < availableHeight - 50) {
        int cut = remainingTitle.length();
        while (cut > 0 && tft.textWidth(remainingTitle.substring(0, cut)) > maxWidth) {
            cut--;
        }
        
        if (cut == 0) cut = 1;
        
        int lastSpace = remainingTitle.substring(0, cut).lastIndexOf(' ');
        if (lastSpace > 0 && cut < remainingTitle.length()) {
            cut = lastSpace;
        }
        
        String line = remainingTitle.substring(0, cut);
        tft.setCursor(10, y);
        tft.print(line);
        
        y += lineHeight;
        remainingTitle = remainingTitle.substring(cut);
        remainingTitle.trim();
    }
    
    y += 8; // Espaçamento entre título e corpo
    
    // Separador visual
    tft.drawFastHLine(10, y, SCREEN_WIDTH - 20, TFT_DARKGREY);
    y += 10;
    
    // Corpo COMPLETO (Fonte 1, todo o texto disponível)
    tft.setTextFont(1);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    
    String remainingBody = corpo;
    
    while (remainingBody.length() > 0 && y < SCREEN_HEIGHT - 25) {
        int cut = remainingBody.length();
        while (cut > 0 && tft.textWidth(remainingBody.substring(0, cut)) > maxWidth) {
            cut--;
        }
        
        if (cut == 0) cut = 1;
        
        int lastSpace = remainingBody.substring(0, cut).lastIndexOf(' ');
        if (lastSpace > 0 && cut < remainingBody.length()) {
            cut = lastSpace;
        }
        
        String line = remainingBody.substring(0, cut);
        tft.setCursor(10, y);
        tft.print(line);
        
        y += lineHeight;
        remainingBody = remainingBody.substring(cut);
        remainingBody.trim();
    }
    
    // Indicador de continuação se há mais texto
    if (remainingBody.length() > 0) {
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.setCursor(SCREEN_WIDTH - 40, SCREEN_HEIGHT - 22);
        tft.print("[...]");
    }
    
    drawFooter();
}

// ==================== CONTROLADOR DE SLIDES ====================

// ==================== CONTROLADOR DE SLIDES CORRIGIDO ====================

void drawCurrentSlide() {
    // Slides fixos (0-14)
    if (currentSlide < BASE_FIXED_SLIDES) {
        switch (currentSlide) {
            case 0:  drawSlide_WeatherCurrent(); break;
            case 1:  drawSlide_Forecast3Days(); break;
            case 2:  drawSlide_ForecastHourly(); break;
            case 3:  drawSlide_MarineConditions(); break;
            case 4:  drawSlide_SensorsIndoor(); break;
            case 5:  drawSlide_SystemOverview(); break;
            case 6:  drawSlide_TempComparison(); break;
            case 7:  drawSlide_HumidityChart(); break;
            case 8:  drawSlide_Dashboard(); break;
            case 9:  drawSlide_ConnectionStatus(); break;
            case 10: drawSlide_ESP32Info(); break;
            case 11: drawSlide_APOD(); break;
            case 12: drawSlide_DataStatus(); break;
            case 13: drawSlide_Alerts(); break;
            case 14: drawSlide_CompleteSummary(); break;
            // O caso 15 e superiores são tratados no bloco 'else'
        }
    } 
    // Slides de notícias dinâmicos (15+)
    else {
        int newsIndex = currentSlide - BASE_FIXED_SLIDES;
        if (newsIndex < newsCount) {
            drawSlide_NewsSingle(newsIndex);
        } else {
            // Se o índice da notícia for inválido, volte ao primeiro slide
            currentSlide = 0;
            drawSlide_WeatherCurrent();
        }
    }
}



// ==================== SETUP ====================

void setup() {
    Serial.begin(115200);
    delay(500);
    
    Serial.println("\n\n=================================");
    Serial.println("ESP32 Multi-Slide Dashboard");
    Serial.println("=================================\n");
    
    // Inicializar display
    tft.init();
    tft.setRotation(3);  // Landscape
    tft.fillScreen(TFT_BLACK);
    
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextFont(2);
    tft.setCursor(20, 60);
    tft.print("Iniciando...");
    
    tft.setTextFont(1);
    tft.setCursor(20, 90);
    tft.print("Conectando WiFi...");
    
    // Conectar WiFi
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
    
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 30) {
        delay(500);
        Serial.print(".");
        tft.print(".");
        attempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nWiFi conectado!");
        Serial.print("IP: ");
        Serial.println(WiFi.localIP());
        
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.setTextFont(2);
        tft.setCursor(20, 60);
        tft.print("WiFi OK!");
        tft.setTextFont(1);
        tft.setCursor(20, 90);
        tft.print(WiFi.localIP().toString());
        delay(2000);
    } else {
        Serial.println("\nFalha ao conectar WiFi!");
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setTextFont(2);
        tft.setCursor(20, 60);
        tft.print("WiFi ERRO!");
        delay(5000);
        ESP.restart();
    }
    
    // Inicializar NTP
    timeClient.begin();
    timeClient.setTimeOffset(0);  // UTC (ajuste conforme timezone)
    
    // Fetch inicial de dados
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setTextFont(2);
    tft.setCursor(20, 60);
    tft.print("Carregando dados...");
    
    fetchAllData();
    
    delay(1000);
    
    // Desenhar primeiro slide
    drawCurrentSlide();
    
    Serial.println("Setup completo!");
    Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());
}

// ==================== LOOP ====================

void loop() {
    unsigned long now = millis();
    
    // Atualizar NTP
    static unsigned long lastNTP = 0;
    if (now - lastNTP > 10000) {
        timeClient.update();
        currentTime = timeClient.getFormattedTime().substring(0, 5);
        lastNTP = now;
    }
    
    // Fetch periódico de dados
    if (now - lastDataFetch > FETCH_INTERVAL) {
        Serial.println("Refreshing data...");
        fetchAllData();  // Esta função já atualiza lastUpdateTime
        lastDataFetch = now;
        drawCurrentSlide();
    }
    
    // Transição de slides
    if (now - lastSlideChange > SLIDE_INTERVAL) {
        if (totalSlides > 0) {
            currentSlide = (currentSlide + 1) % totalSlides;
        } else {
            currentSlide = 0;
        }
        
        Serial.printf("Slide: %d/%d | Heap: %u\n", 
                     currentSlide + 1, totalSlides, ESP.getFreeHeap());
        
        drawCurrentSlide();
        lastSlideChange = now;
    }
    
    // Reconectar WiFi se necessário
    static unsigned long lastWiFiCheck = 0;
    if (now - lastWiFiCheck > 30000) {
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("WiFi desconectado - reconectando...");
            WiFi.reconnect();
        }
        lastWiFiCheck = now;
    }
    
    delay(100);
}