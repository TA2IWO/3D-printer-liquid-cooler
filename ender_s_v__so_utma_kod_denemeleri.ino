/*  SELİM BURAK KUL
 *  20.02.2025
 *  Almanya'dan Ankara'ya ikinci gelişimde bitirdiğim kod.
 *  
 *  Arduino enerjilendiğinde röle çekilir. Baskı başladığında pompa çalışmaya başlar ve radyatör aktif hale gelir. 
 *  (ilk çalıştırma esnasında pompa sistemi 10 dakika çalışacaktır bunun sebebi uzun süreli kapalı kalma durumlarında 
 *  hortumlardaki suyun geri çekilmiş olması ihtimaline karşı sistemin tekrar çalışır duruma geldiğne emin olmak için.) 
 *  Su sıcaklığı 30°C'yi geçerse, sıcaklık 28°C'ye düşene kadar radyatör üzerindeki fan çalışmaya devam eder. 
 *  Baskı esnasında anakart 35°C'yi geçerse buzzer ile ikaz verilir.
 *  Baskı bittiğinde buzzer ile bitişi andıran başka bir melodi çalar, pompa ve fan kapanır. 
 *  5 saniye bekledikten sonra röleye giden enerji kesilir ve yazıcı tamamen kapanmış olur.
 *  Röleye paralel olan anahtar açık bırakılarak, otomatik kapanma özelliği pasif hale getirilebilir. 
 *  Yazılım her baskı başlangıç ve bitişini anlayıp kendini resetler.
 *  Bu sayede baskı bitişinde döngüde kalarak sürekli melodi çalmaz, bir kez çaldıktan sonra durur ve yeni baskıyı bekler.
 *  
 *  Buradan geleceğe ümit ve sevgiyle... 
 */


// NTC termistör bağlantıları
const int ntcWaterPin = A2;  // Sıvı sıcaklığını ölçen NTC
const int ntcBoardPin = A1;  // Anakart sıcaklığını ölçen NTC

// Gerilim bölücü bağlantısı 24 v algılaması baskı başlangıcını algılamak için
const int voltagePin = A3;   

// Motor 1 (Fan) bağlantıları
const int motor1IN1 = 6;
const int motor1IN2 = 7;
const int motor1PWM = 10;

// Motor 2 (Pompa) bağlantıları
const int motor2IN1 = 4;
const int motor2IN2 = 5;
const int motor2PWM = 9;

// Buzzer bağlantısı
const int buzzerPin = 3;
// Röle bağlantısı
const int role   =   11;
// Röle ile eş zamanlı çalışacak led bağlantısı
const int led    =   13;

// Termistör hesaplamaları için sabitler
const float beta1 = 3950.0;
const float beta2 = 3390.0;
const float r251 = 10000.0;
const float r252 = 6450.0;
const float t0 = 298.15;

// Çalışma sıcaklıkları
const float fanOnTemp = 30.0;
const float fanOffTemp = 28.0;
const float boardOverheatTemp = 500.0; // Anakart sıcaklığı alarm eşiği

// Gerilim bölücü hesaplamaları
const float voltageDividerRatio = (10.0 + 33.0) / 10.0;  // 33k + 10k bölücü
const float voltageThreshold = 10.0;   // Çalışma için gereken minimum gerilim
unsigned long lastVoltageTime = 0;    // Son geçerli voltaj okuması zamanı
const unsigned long shutdownDelay = 60000*10;  // 1 dakika (60000 ms) baskı sonrası 10 dakika beklemek için gereken süre

// Baskı bitiş melodisinin çalınıp çalınmadığını takip eden bayrak
bool successMelodyPlayed = false;  
bool voltageDropped = false;  // Gerilim 10V'un altına düştü mü?

void setup() {
  pinMode(motor1IN1, OUTPUT);
  pinMode(motor1IN2, OUTPUT);
  pinMode(motor1PWM, OUTPUT);

  pinMode(motor2IN1, OUTPUT);
  pinMode(motor2IN2, OUTPUT);
  pinMode(motor2PWM, OUTPUT);

  pinMode(voltagePin, INPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(role, OUTPUT);
  pinMode(led, OUTPUT);
  
  digitalWrite(role, HIGH);
  digitalWrite(led, HIGH);
  delay(2000);
  
  Serial.begin(9600);
}

void loop() {
  motor2Forward(); //
  
  float voltage = readVoltage();
  float waterTemp = readTemperature(ntcWaterPin, beta1, r251);
  float boardTemp = readTemperature(ntcBoardPin, beta2, r252); 

  Serial.print("Gerilim: ");
  Serial.print(voltage);
  Serial.print("V, Sıvı Sıcaklığı: ");
  Serial.print(waterTemp);
  Serial.print("C, Anakart Sıcaklığı: ");
  Serial.print(boardTemp);
  Serial.println("C");

  if (voltage >= voltageThreshold) {
    lastVoltageTime = millis();
    
    // Eğer daha önce gerilim 10V'un altına düştüyse ve şimdi tekrar yükseldiyse, bayrakları sıfırla
    if (voltageDropped) {
      successMelodyPlayed = false;
      voltageDropped = false;
    }
  } else {
    voltageDropped = true;  // Gerilim 10V'un altına düştüğünü işaretle
  }

  if (millis() - lastVoltageTime >= shutdownDelay) {    // baskı bittiğinde çalışacak bölüm
    if (!successMelodyPlayed) {  // Melodi daha önce çalınmadıysa çal
      playSuccessMelody();
      successMelodyPlayed = true; // Bir kez çalındı olarak işaretle
    }
    motor1Stop();
    motor2Stop();
    Serial.println("Gerilim kesildi, sistem kapatıldı!");
    delay(5000);    // röle kapanmadan önce5 saniye beklemek için
    digitalWrite(led, LOW);
    digitalWrite(role, LOW);
    return;
  }

  if (waterTemp >= fanOnTemp) {
    motor1Forward();
  } else if(waterTemp <= fanOffTemp) {
    motor1Stop();
  }

  if (boardTemp >= boardOverheatTemp) { 
    playAlarm();
  } else if(boardTemp <= boardOverheatTemp) {
    noTone(buzzerPin);
  }

  delay(1000);
}

// NTC termistörden sıcaklık okuma fonksiyonu
float readTemperature(int pin, int beta, int r25) {
  int analogValue = analogRead(pin);
  float resistance = (1023.0 / analogValue - 1.0) * r25;
  float temperature = 1.0 / ((log(resistance / r25) / beta) + (1.0 / t0)) - 273.15;
  return temperature;
}

// Gerilim bölücüden 24V olup olmadığını kontrol etme fonksiyonu
float readVoltage() {
  int analogValue = analogRead(voltagePin);
  float measuredVoltage = (analogValue * 5.0) / 1023.0;
  return measuredVoltage * voltageDividerRatio;
}

// Fanı çalıştırma fonksiyonu
void motor1Forward() {
  digitalWrite(motor1IN1, HIGH);
  digitalWrite(motor1IN2, LOW);
  analogWrite(motor1PWM, 255);  // Fan PWM desteklemediği için tam güç çalıştırılmalı
}

// Fanı durdurma fonksiyonu
void motor1Stop() {
  digitalWrite(motor1IN1, LOW);
  digitalWrite(motor1IN2, LOW);
  analogWrite(motor1PWM, 0);
}

// Pompayı çalıştırma fonksiyonu
void motor2Forward() {
  digitalWrite(motor2IN1, LOW);
  digitalWrite(motor2IN2, HIGH);
  analogWrite(motor2PWM, 120);   // Pompa hızı
}

// Pompayı durdurma fonksiyonu
void motor2Stop() {
  digitalWrite(motor2IN1, LOW);
  digitalWrite(motor2IN2, LOW);
  analogWrite(motor2PWM, 0);
}

// Buzzer alarm fonksiyonu
  void playAlarm() {
  Serial.println("Anakart sıcaklığı yüksek! İkaz veriliyor.");
  for (int i = 0; i < 3; i++) { // 3 kez beep sesi
    tone(buzzerPin, 1000); // 1000 Hz frekansında bip sesi
    delay(500);  // 0.5 saniye çal
    noTone(buzzerPin);
    delay(250);  // 0.25 saniye duraklama
  noTone(buzzerPin);  // Buzzerı kapat
 }
}

// Baskı bitişini belirten melodi fonksiyonu
void playSuccessMelody() {
  tone(buzzerPin, 1000, 200);  // 1000 Hz - Kısa başlangıç
  delay(250);
  tone(buzzerPin, 1300, 200);  // 1300 Hz - Yükseliyor
  delay(250);
  tone(buzzerPin, 1600, 250);  // 1600 Hz - Daha belirgin
  delay(300);
  tone(buzzerPin, 2000, 300);  // 2000 Hz - Coşku artıyor
  delay(350);
  tone(buzzerPin, 2500, 400);  // 2500 Hz - Mutlu zirve
  delay(450);
  tone(buzzerPin, 1800, 300);  // 1800 Hz - Tatlı bir iniş
  delay(350);
  tone(buzzerPin, 2200, 500);  // 2200 Hz - Güzel bir kapanış
  delay(600);

  noTone(buzzerPin);  // Buzzerı kapat
}
