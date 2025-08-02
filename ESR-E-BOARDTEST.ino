/*
 * ESR-E 보드 부품 테스트 프로그램
 * 모든 연결된 하드웨어 컴포넌트의 정상 작동을 확인하고
 * OLED 디스플레이에 결과를 표시하는 시스템
 */

// ========== 라이브러리 포함 ==========
// 각 하드웨어 컴포넌트를 제어하기 위한 필수 라이브러리들
#include <Adafruit_SSD1306.h>  // OLED 디스플레이 제어용
#include <Adafruit_NeoPixel.h>  // WS2812B LED 스트립 제어용
#include <DHT.h>               // DHT22 온습도 센서용
#include <SD.h>                // SD카드 파일시스템 제어용
#include <SPI.h>               // SPI 통신 프로토콜 (SD카드용)
#include <Wire.h>              // I2C 통신 프로토콜 (OLED용)

// ========== 하드웨어 핀 정의 ==========
// ESP32의 GPIO 핀 번호를 각 컴포넌트에 매핑
#define WS2812B_PIN 4      // WS2812B LED 스트립 데이터 핀
#define OLED_SDA 8         // OLED I2C 데이터 라인
#define OLED_SCL 9         // OLED I2C 클럭 라인
#define SD_CS 10           // SD카드 SPI 칩 셀렉트 핀
#define SD_MOSI 11         // SD카드 SPI 마스터 출력, 슬레이브 입력
#define SD_SCK 12          // SD카드 SPI 클럭 핀
#define SD_MISO 13         // SD카드 SPI 마스터 입력, 슬레이브 출력
#define DHT22_PIN 21       // DHT22 온습도 센서 데이터 핀
#define BUTTON_PIN 6       // 사용자 입력 버튼 핀
#define BUZZER_PIN 48      // 패시브 부저 출력 핀
#define LDR_PIN 2          // 조도 센서(LDR) 아날로그 입력 핀
#define TRIMMER_PIN 1      // 트리머 가변저항 아날로그 입력 핀
#define LED_R_PIN 41       // RGB LED 빨간색 PWM 핀
#define LED_G_PIN 42       // RGB LED 초록색 PWM 핀
#define LED_B_PIN 17       // RGB LED 파란색 PWM 핀

// ========== 시스템 상수 정의 ==========
#define NUM_PIXELS 10      // WS2812B LED 스트립의 LED 개수
#define OLED_WIDTH 128     // OLED 디스플레이 가로 해상도
#define OLED_HEIGHT 64     // OLED 디스플레이 세로 해상도
#define OLED_RESET -1      // OLED 리셋 핀 (사용하지 않음)
#define DHT_TYPE DHT22     // DHT 센서 타입 지정
#define TOTAL_PAGES 4      // OLED에 표시할 총 페이지 수

// ========== 하드웨어 객체 생성 ==========
// 각 컴포넌트 제어를 위한 객체 인스턴스 생성
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);
// OLED 디스플레이 객체: 128x64 해상도, I2C 통신 사용

Adafruit_NeoPixel strip(NUM_PIXELS, WS2812B_PIN, NEO_GRB + NEO_KHZ800);
// WS2812B LED 스트립 객체: 10개 LED, GPIO4, GRB 컬러 순서, 800kHz 신호

DHT dht(DHT22_PIN, DHT_TYPE);
// DHT22 온습도 센서 객체: GPIO21에 연결된 DHT22 타입

// ========== 전역 변수 선언 ==========
// 프로그램 전체에서 사용되는 상태 변수들
int currentPage = 0;                    // 현재 표시 중인 OLED 페이지 번호
bool buttonPressed = false;             // 버튼 현재 상태
bool lastButtonState = HIGH;            // 버튼 이전 상태 (디바운싱용)
unsigned long lastDebounceTime = 0;     // 마지막 버튼 상태 변화 시간
const unsigned long debounceDelay = 50; // 디바운싱 지연 시간 (50ms)

// ========== 테스트 결과 저장 구조체 ==========
// 모든 컴포넌트의 테스트 결과와 센서 데이터를 저장
struct TestResults {
  // 각 컴포넌트의 작동 상태 (true: 정상, false: 오류)
  bool oled_ok = false;       // OLED 디스플레이 상태
  bool ws2812b_ok = false;    // WS2812B LED 스트립 상태
  bool sd_ok = false;         // SD카드 상태
  bool dht22_ok = false;      // DHT22 센서 상태
  bool button_ok = false;     // 버튼 상태
  bool buzzer_ok = false;     // 부저 상태
  bool ldr_ok = false;        // 조도 센서 상태
  bool trimmer_ok = false;    // 트리머 상태
  bool rgb_led_ok = false;    // RGB LED 상태
  
  // 센서에서 읽어온 실제 데이터 값들
  float temperature = 0;      // DHT22 온도 값 (섭씨)
  float humidity = 0;         // DHT22 습도 값 (%)
  int ldr_value = 0;          // LDR 조도 센서 값 (0-4095)
  int trimmer_value = 0;      // 트리머 값 (0-4095)
} testResults;

// ========== 초기 설정 함수 ==========
void setup() {
  // 시리얼 통신 초기화 (디버깅 및 모니터링용)
  Serial.begin(115200);
  Serial.println("ESP32 DevKit C Component Test Starting...");
  
  // ========== I2C 통신 초기화 ==========
  // OLED 디스플레이와의 I2C 통신을 위한 핀 설정
  Wire.begin(OLED_SDA, OLED_SCL);
  
  // ========== OLED 디스플레이 초기화 ==========
  // SSD1306 OLED 컨트롤러 초기화 및 기본 설정
  if(display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    testResults.oled_ok = true;          // 초기화 성공 시 상태 업데이트
    display.clearDisplay();              // 화면 지우기
    display.setTextSize(1);              // 텍스트 크기 설정 (1배)
    display.setTextColor(SSD1306_WHITE); // 텍스트 색상을 흰색으로 설정
    display.setCursor(0, 0);             // 커서를 화면 좌상단으로 이동
    display.println("Initializing...");   // 초기화 메시지 출력
    display.display();                   // 화면에 실제 표시
    Serial.println("OLED: Initialized successfully");
  } else {
    Serial.println("OLED: Initialization failed");
  }
  
  // ========== WS2812B LED 스트립 초기화 ==========
  // NeoPixel LED 스트립 초기화 및 모든 LED 끄기
  strip.begin();                         // LED 스트립 초기화
  strip.show();                          // 모든 LED 끄기 (기본값: 0,0,0)
  testResults.ws2812b_ok = true;         // WS2812B 초기화 완료 표시
  Serial.println("WS2812B: Initialized successfully");
  
  // ========== DHT22 온습도 센서 초기화 ==========
  dht.begin();                           // DHT22 센서 초기화
  Serial.println("DHT22: Initialized");
  
  // ========== GPIO 핀 모드 설정 ==========
  // 각 컴포넌트에 연결된 핀들의 입출력 모드 설정
  pinMode(BUTTON_PIN, INPUT_PULLUP);     // 버튼: 내부 풀업 저항 활성화 입력
  pinMode(BUZZER_PIN, OUTPUT);           // 부저: 디지털 출력
  pinMode(LED_R_PIN, OUTPUT);            // RGB LED 빨강: PWM 출력
  pinMode(LED_G_PIN, OUTPUT);            // RGB LED 초록: PWM 출력
  pinMode(LED_B_PIN, OUTPUT);            // RGB LED 파랑: PWM 출력
  pinMode(LDR_PIN, INPUT);               // 조도 센서: 아날로그 입력
  pinMode(TRIMMER_PIN, INPUT);           // 트리머: 아날로그 입력
  Serial.println("GPIO pins: Configured");
  
  // ========== SPI 통신 및 SD카드 초기화 ==========
  // SD카드와의 SPI 통신을 위한 핀 설정 및 초기화
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);  // SPI 핀 설정
  if (SD.begin(SD_CS)) {                       // SD카드 초기화 시도
    testResults.sd_ok = true;                  // 성공 시 상태 업데이트
    Serial.println("SD Card: Initialized successfully");
  } else {
    Serial.println("SD Card: Initialization failed");
  }
  
  // ========== 시스템 안정화 대기 ==========
  delay(2000);  // 모든 하드웨어가 안정화될 때까지 2초 대기
  
  // ========== 초기 종합 테스트 실행 ==========
  runAllTests();  // 모든 컴포넌트에 대한 기본 테스트 수행
}

// ========== 메인 루프 함수 ==========
void loop() {
  // 매 루프마다 실행되는 주요 기능들
  
  checkButton();    // 버튼 입력 상태 확인 및 처리
  updateDisplay();  // OLED 디스플레이 내용 업데이트
  
  // ========== WS2812B 무지개 데모 실행 ==========
  // LED 스트립이 정상 작동하는 경우에만 무지개 패턴 표시
  if (testResults.ws2812b_ok) {
    rainbowDemo();
  }
  
  delay(100);  // CPU 부하 감소를 위한 짧은 지연
}

// ========== 버튼 입력 처리 함수 ==========
// 디바운싱 처리가 포함된 버튼 상태 감지 및 페이지 전환
void checkButton() {
  bool reading = digitalRead(BUTTON_PIN);  // 현재 버튼 상태 읽기
  
  // ========== 버튼 상태 변화 감지 ==========
  if (reading != lastButtonState) {
    lastDebounceTime = millis();  // 상태 변화 시간 기록
  }
  
  // ========== 디바운싱 처리 ==========
  // 지정된 지연 시간이 지나면 실제 버튼 상태 변화로 인정
  if ((millis() - lastDebounceTime) > debounceDelay) {
    if (reading != buttonPressed) {
      buttonPressed = reading;
      
      // ========== 버튼 눌림 이벤트 처리 ==========
      if (buttonPressed == LOW) { // 풀업 저항 사용으로 LOW가 눌림 상태
        testResults.button_ok = true;                        // 버튼 테스트 완료 표시
        currentPage = (currentPage + 1) % TOTAL_PAGES;       // 다음 페이지로 순환
        
        // ========== 버튼 피드백 제공 ==========
        // 사용자에게 버튼 입력이 인식되었음을 알려주는 피드백
        if (testResults.buzzer_ok) {
          tone(BUZZER_PIN, 1000, 100);  // 1000Hz 톤을 100ms 동안 재생
        }
        
        // RGB LED로 시각적 피드백 (흰색 깜빡임)
        setRGBColor(255, 255, 255);  // 흰색으로 켜기
        delay(100);                  // 100ms 유지
        setRGBColor(0, 0, 0);        // 끄기
        
        Serial.print("Button pressed - Switched to page: ");
        Serial.println(currentPage + 1);
      }
    }
  }
  
  lastButtonState = reading;  // 다음 비교를 위해 현재 상태 저장
}

// ========== 종합 테스트 실행 함수 ==========
// 모든 컴포넌트에 대한 기본 기능 테스트 수행
void runAllTests() {
  Serial.println("Running comprehensive component tests...");
  
  // ========== 테스트 진행 상황 OLED에 표시 ==========
  if (testResults.oled_ok) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("Running Tests...");
    display.display();
  }
  
  // ========== 각 컴포넌트별 개별 테스트 실행 ==========
  testDHT22();     // DHT22 온습도 센서 테스트
  testLDR();       // LDR 조도 센서 테스트
  testTrimmer();   // 트리머 가변저항 테스트
  testBuzzer();    // 부저 출력 테스트
  testRGBLED();    // RGB LED 출력 테스트
  testSDCard();    // SD카드 읽기/쓰기 테스트
  
  Serial.println("All component tests completed!");
}

// ========== DHT22 온습도 센서 테스트 ==========
void testDHT22() {
  Serial.println("Testing DHT22 sensor...");
  
  // DHT22에서 온도와 습도 데이터 읽기
  float temp = dht.readTemperature();  // 섭씨 온도 읽기
  float hum = dht.readHumidity();      // 상대습도 읽기
  
  // ========== 데이터 유효성 검사 ==========
  // NaN(Not a Number) 체크로 센서 정상 작동 여부 확인
  if (!isnan(temp) && !isnan(hum)) {
    testResults.dht22_ok = true;        // 테스트 성공 표시
    testResults.temperature = temp;     // 온도 값 저장
    testResults.humidity = hum;         // 습도 값 저장
    Serial.print("DHT22: OK - Temperature: ");
    Serial.print(temp);
    Serial.print("°C, Humidity: ");
    Serial.print(hum);
    Serial.println("%");
  } else {
    Serial.println("DHT22: FAIL - Unable to read sensor data");
  }
}

// ========== LDR 조도 센서 테스트 ==========
void testLDR() {
  Serial.println("Testing LDR sensor...");
  
  // 아날로그 핀에서 조도 센서 값 읽기 (0-4095 범위)
  int value = analogRead(LDR_PIN);
  
  // ========== 값 범위 검증 ==========
  // ESP32의 12비트 ADC 범위 내에 있는지 확인
  if (value >= 0 && value <= 4095) {
    testResults.ldr_ok = true;          // 테스트 성공 표시
    testResults.ldr_value = value;      // 조도 값 저장
    Serial.print("LDR: OK - Value: ");
    Serial.println(value);
  } else {
    Serial.println("LDR: FAIL - Value out of range");
  }
}

// ========== 트리머 가변저항 테스트 ==========
void testTrimmer() {
  Serial.println("Testing Trimmer...");
  
  // 아날로그 핀에서 트리머 값 읽기 (0-4095 범위)
  int value = analogRead(TRIMMER_PIN);
  
  // ========== 값 범위 검증 ==========
  // ESP32의 12비트 ADC 범위 내에 있는지 확인
  if (value >= 0 && value <= 4095) {
    testResults.trimmer_ok = true;      // 테스트 성공 표시
    testResults.trimmer_value = value;  // 트리머 값 저장
    Serial.print("Trimmer: OK - Value: ");
    Serial.println(value);
  } else {
    Serial.println("Trimmer: FAIL - Value out of range");
  }
}

// ========== 부저 출력 테스트 ==========
void testBuzzer() {
  Serial.println("Testing Buzzer...");
  
  // ========== 부저 테스트 멜로디 재생 ==========
  // 두 개의 서로 다른 주파수로 부저 정상 작동 확인
  tone(BUZZER_PIN, 1500, 200);  // 1500Hz 톤을 200ms 동안 재생
  delay(300);                   // 톤 사이의 간격
  tone(BUZZER_PIN, 2000, 200);  // 2000Hz 톤을 200ms 동안 재생
  delay(300);                   // 완료 후 대기
  
  testResults.buzzer_ok = true;  // 테스트 완료 표시
  Serial.println("Buzzer: OK - Test melody played");
}

// ========== RGB LED 출력 테스트 ==========
void testRGBLED() {
  Serial.println("Testing RGB LED...");
  
  // ========== 순차적 색상 테스트 ==========
  // 각 색상을 순서대로 표시하여 RGB LED 정상 작동 확인
  
  // 빨간색 테스트
  setRGBColor(255, 0, 0);
  delay(300);
  
  // 초록색 테스트
  setRGBColor(0, 255, 0);
  delay(300);
  
  // 파란색 테스트
  setRGBColor(0, 0, 255);
  delay(300);
  
  // 흰색 테스트 (모든 색상 동시)
  setRGBColor(255, 255, 255);
  delay(300);
  
  // LED 끄기
  setRGBColor(0, 0, 0);
  
  testResults.rgb_led_ok = true;  // 테스트 완료 표시
  Serial.println("RGB LED: OK - Color sequence test completed");
}

// ========== SD카드 읽기/쓰기 테스트 ==========
void testSDCard() {
  Serial.println("Testing SD Card...");
  
  // SD카드 초기화가 성공한 경우에만 파일 테스트 진행
  if (testResults.sd_ok) {
    // ========== 파일 쓰기 테스트 ==========
    File testFile = SD.open("/test.txt", FILE_WRITE);
    if (testFile) {
      testFile.println("ESP32 Test");  // 테스트 문자열 쓰기
      testFile.close();                // 파일 닫기
      
      // ========== 파일 읽기 테스트 ==========
      testFile = SD.open("/test.txt");
      if (testFile) {
        String content = testFile.readString();  // 파일 내용 전체 읽기
        testFile.close();                        // 파일 닫기
        
        // ========== 내용 검증 ==========
        // 쓴 내용이 올바르게 읽혔는지 확인
        if (content.indexOf("ESP32 Test") >= 0) {
          Serial.println("SD Card: OK - Read/Write test passed");
        } else {
          testResults.sd_ok = false;
          Serial.println("SD Card: FAIL - Content verification failed");
        }
      } else {
        testResults.sd_ok = false;
        Serial.println("SD Card: FAIL - Unable to read test file");
      }
    } else {
      testResults.sd_ok = false;
      Serial.println("SD Card: FAIL - Unable to create test file");
    }
  } else {
    Serial.println("SD Card: SKIP - Not initialized");
  }
}

// ========== RGB LED 색상 설정 함수 ==========
// PWM을 사용하여 RGB LED의 각 색상 강도 조절
void setRGBColor(int r, int g, int b) {
  // 0-255 범위의 색상 값을 각 LED 핀에 PWM 신호로 출력
  analogWrite(LED_R_PIN, r);  // 빨간색 강도 설정
  analogWrite(LED_G_PIN, g);  // 초록색 강도 설정
  analogWrite(LED_B_PIN, b);  // 파란색 강도 설정
}

// ========== WS2812B 무지개 데모 함수 ==========
// LED 스트립에 연속적으로 변화하는 무지개 패턴 표시
void rainbowDemo() {
  // ========== 타이밍 제어를 위한 정적 변수 ==========
  static unsigned long lastUpdate = 0;  // 마지막 업데이트 시간
  static int colorIndex = 0;             // 현재 색상 인덱스
  
  // ========== 업데이트 주기 제어 (100ms마다) ==========
  if (millis() - lastUpdate > 100) {
    // ========== 각 LED에 대해 무지개 색상 계산 ==========
    for (int i = 0; i < NUM_PIXELS; i++) {
      // HSV 색상 공간에서 각 LED의 색조(Hue) 계산
      // 각 LED는 25도씩 차이나는 색상으로 설정
      int hue = (colorIndex + i * 25) % 360;
      
      // HSV를 RGB로 변환하여 LED에 설정
      // hue * 182는 Adafruit 라이브러리의 HSV 스케일 조정
      strip.setPixelColor(i, strip.ColorHSV(hue * 182));
    }
    
    strip.show();  // 모든 LED에 새로운 색상 적용
    
    // ========== 다음 프레임을 위한 색상 인덱스 증가 ==========
    colorIndex = (colorIndex + 10) % 360;  // 10도씩 색상 회전
    lastUpdate = millis();                  // 업데이트 시간 기록
  }
}

// ========== OLED 디스플레이 업데이트 함수 ==========
// 현재 페이지에 따라 적절한 내용을 OLED에 표시
void updateDisplay() {
  // ========== 업데이트 주기 제어 변수 ==========
  static unsigned long lastDisplayUpdate = 0;
  
  // ========== 500ms마다 디스플레이 업데이트 ==========
  if (millis() - lastDisplayUpdate > 500) {
    if (testResults.oled_ok) {  // OLED가 정상 작동하는 경우에만
      display.clearDisplay();   // 화면 지우기
      display.setCursor(0, 0);  // 커서를 좌상단으로 이동
      
      // ========== 현재 페이지에 따른 내용 표시 ==========
      switch (currentPage) {
        case 0:
          displayPage1();  // 시스템 상태 페이지
          break;
        case 1:
          displayPage2();  // 센서 데이터 페이지
          break;
        case 2:
          displayPage3();  // 제어 장치 페이지
          break;
        case 3:
          displayPage4();  // 실시간 데이터 페이지
          break;
      }
      
      // ========== 페이지 번호 표시 ==========
      // 화면 우하단에 현재 페이지 정보 표시
      display.setCursor(100, 56);
      display.print("P");
      display.print(currentPage + 1);
      display.print("/");
      display.print(TOTAL_PAGES);
      
      display.display();  // 화면에 실제 표시
    }
    lastDisplayUpdate = millis();  // 업데이트 시간 기록
  }
}

// ========== 페이지 1: 시스템 상태 표시 ==========
// 모든 하드웨어 컴포넌트의 기본 작동 상태 요약
void displayPage1() {
  display.setTextSize(1);  // 텍스트 크기 설정
  display.println("=== System Status ===");
  display.println();  // 빈 줄 추가
  
  // ========== 각 컴포넌트 상태 표시 ==========
  display.print("OLED: ");
  display.println(testResults.oled_ok ? "OK" : "FAIL");
  
  display.print("WS2812B: ");
  display.println(testResults.ws2812b_ok ? "OK" : "FAIL");
  
  display.print("SD Card: ");
  display.println(testResults.sd_ok ? "OK" : "FAIL");
  
  display.print("DHT22: ");
  display.println(testResults.dht22_ok ? "OK" : "FAIL");
  
  display.print("Button: ");
  // 버튼은 아직 눌리지 않았으면 "Press" 표시
  display.println(testResults.button_ok ? "OK" : "Press");
}

// ========== 페이지 2: 센서 데이터 표시 ==========
// DHT22 온습도 센서와 LDR 조도 센서의 실제 측정값 표시
void displayPage2() {
  display.setTextSize(1);
  display.println("=== Sensors ===");
  display.println();
  
  // ========== DHT22 온습도 데이터 표시 ==========
  if (testResults.dht22_ok) {
    display.print("Temp: ");
    display.print(testResults.temperature, 1);  // 소수점 1자리까지 표시
    display.println(" C");
    
    display.print("Humidity: ");
    display.print(testResults.humidity, 1);     // 소수점 1자리까지 표시
    display.println(" %");
  } else {
    display.println("DHT22: No Data");
  }
  
  display.println();  // 빈 줄
  
  // ========== LDR 조도 센서 데이터 표시 ==========
  display.print("LDR: ");
  if (testResults.ldr_ok) {
    display.print(testResults.ldr_value);
    display.println(" / 4095");  // 12비트 ADC 최대값 표시
  } else {
    display.println("FAIL");
  }
}

// ========== 페이지 3: 제어 장치 상태 표시 ==========
// 사용자 입력 및 출력 장치들의 상태와 사용법 안내
void displayPage3() {
  display.setTextSize(1);
  display.println("=== Controls ===");
  display.println();
  
  // ========== 트리머 가변저항 값 표시 ==========
  display.print("Trimmer: ");
  if (testResults.trimmer_ok) {
    display.print(testResults.trimmer_value);
    display.println(" / 4095");  // 12비트 ADC 최대값 표시
  } else {
    display.println("FAIL");
  }
  
  // ========== 부저 상태 표시 ==========
  display.print("Buzzer: ");
  display.println(testResults.buzzer_ok ? "OK" : "FAIL");
  
  // ========== RGB LED 상태 표시 ==========
  display.print("RGB LED: ");
  display.println(testResults.rgb_led_ok ? "OK" : "FAIL");
  
  display.println();  // 빈 줄
  
  // ========== 사용법 안내 ==========
  display.println("Press button to");
  display.println("cycle pages");
}

// ========== 페이지 4: 실시간 데이터 표시 ==========
// 센서값들을 실시간으로 업데이트하여 표시
void displayPage4() {
  display.setTextSize(1);
  display.println("=== Live Data ===");
  display.println();
  
  // ========== 실시간 센서 값 업데이트 ==========
  // 이 페이지가 표시될 때마다 최신 센서 값을 읽어옴
  testResults.ldr_value = analogRead(LDR_PIN);        // LDR 값 업데이트
  testResults.trimmer_value = analogRead(TRIMMER_PIN); // 트리머 값 업데이트
  
  // DHT22 센서 값 업데이트 (유효한 값인 경우에만)
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  if (!isnan(temp)) testResults.temperature = temp;   // NaN이 아닌 경우 업데이트
  if (!isnan(hum)) testResults.humidity = hum;        // NaN이 아닌 경우 업데이트
  
  // ========== 압축된 형태로 실시간 데이터 표시 ==========
  // 화면 공간을 효율적으로 사용하여 여러 데이터를 한 줄에 표시
  display.print("T:");
  display.print(testResults.temperature, 1);
  display.print("C H:");
  display.print(testResults.humidity, 0);  // 습도는 정수로 표시
  display.println("%");
  
  display.print("LDR:");
  display.println(testResults.ldr_value);
  
  display.print("Trim:");
  display.println(testResults.trimmer_value);
  
  // ========== 진행 중인 데모 표시 ==========
  display.println("WS2812B: Rainbow");
}