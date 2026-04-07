// ===== ESP32 ROBOT AVOID OBSTACLE (STABLE VERSION) =====
// ĐÃ TÍCH HỢP CHỈNH LỆCH TRÁI/PHẢI VÀ ĐIỀU CHỈNH QUA SERIAL

// IR sensor (NPN)
#define IR_SENSOR_PIN 25

unsigned long irDetectedTime = 0;
bool irDetected = false;
int irDelayMs = 70;  // Delay 200ms trước khi xác nhận (tăng lên để gần hơn)

// Ultrasonic
#define TRIG_LEFT 16
#define ECHO_LEFT 17

#define TRIG_RIGHT 33
#define ECHO_RIGHT 26

// L298N
#define ENA 5
#define ENB 18

#define IN1 19
#define IN2 21
#define IN3 22
#define IN4 23

// ===== SPEED =====
int baseSpeedLeft = 117;     // Tốc độ cơ bản motor trái
int baseSpeedRight = 117;    // Tốc độ cơ bản motor phải
int speedMotorLeft = 117;    // Motor trái (PWM_A) - sẽ được tính toán
int speedMotorRight = 105;   // Motor phải (PWM_B) - GIẢM XUỐNG VÌ BỊ LỆCH TRÁI
int turnSpeed = 200;

int turn90Time = 440;   // chỉnh nếu quay chưa đúng 90°

const int OBSTACLE_THRESHOLD = 22;

// Biến chỉnh lệch (trim)
int leftTrim = 0;        // Chỉnh trái: âm là giảm tốc trái, dương là tăng tốc trái
int rightTrim = -7;      // Chỉnh phải: -7 tương đương speed phải = 110 (117-7)

// PWM
#define PWM_A 0
#define PWM_B 1

// ===== SETUP =====
void setup() {
  Serial.begin(115200);
  delay(1000);  // Đợi Serial sẵn sàng

  pinMode(IR_SENSOR_PIN, INPUT_PULLUP);

  pinMode(TRIG_LEFT, OUTPUT);
  pinMode(ECHO_LEFT, INPUT);

  pinMode(TRIG_RIGHT, OUTPUT);
  pinMode(ECHO_RIGHT, INPUT);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  ledcSetup(PWM_A, 1000, 8);
  ledcSetup(PWM_B, 1000, 8);

  ledcAttachPin(ENA, PWM_A);
  ledcAttachPin(ENB, PWM_B);

  Stop();

  Serial.println("=================================");
  Serial.println("ROBOT AVOID OBSTACLE WITH TRIM");
  Serial.println("=================================");
  Serial.println("Cách dùng Serial Monitor:");
  Serial.println("  L+5 : Tăng tốc trái lên 5");
  Serial.println("  L-3 : Giảm tốc trái xuống 3");
  Serial.println("  R+2 : Tăng tốc phải lên 2");
  Serial.println("  R-4 : Giảm tốc phải xuống 4");
  Serial.println("  P    : In thông số hiện tại");
  Serial.println("=================================");
  
  updateSpeeds();
  printStatus();
}

// ===== LOOP =====
void loop() {
  // Kiểm tra lệnh từ Serial Monitor
  checkSerialCommand();
  
  bool frontIR = checkIR();

  if (frontIR) {
    Stop();
    Serial.println("IR detected -> STOP");

    delay(800);

    int distanceLeft = measureDistance(TRIG_LEFT, ECHO_LEFT);
    delay(60);
    int distanceRight = measureDistance(TRIG_RIGHT, ECHO_RIGHT);

    Serial.print("Left: ");
    Serial.print(distanceLeft);
    Serial.print(" | Right: ");
    Serial.println(distanceRight);

    if (distanceLeft > distanceRight && distanceLeft > OBSTACLE_THRESHOLD) {
      Serial.println("TURN LEFT 90");
      TurnLeft90();
    }
    else if (distanceRight > distanceLeft && distanceRight > OBSTACLE_THRESHOLD) {
      Serial.println("TURN RIGHT 90");
      TurnRight90();
    }
    else {
      Serial.println("BACKWARD");
      Backward();
      delay(450);
      Stop();
      delay(200);
    }
  }
  else {
    Forward();
    delay(120);
  }
}

// ===== KIỂM TRA LỆNH TỪ SERIAL =====
void checkSerialCommand() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    
    if (cmd.length() >= 2) {
      char side = cmd.charAt(0);  // 'L' hoặc 'R'
      char sign = cmd.charAt(1);  // '+' hoặc '-'
      
      if ((side == 'L' || side == 'l' || side == 'R' || side == 'r') && 
          (sign == '+' || sign == '-')) {
        
        int value = cmd.substring(2).toInt();
        if (value > 0) {
          if (side == 'L' || side == 'l') {
            if (sign == '+') leftTrim += value;
            else leftTrim -= value;
            leftTrim = constrain(leftTrim, -50, 50);
          } 
          else if (side == 'R' || side == 'r') {
            if (sign == '+') rightTrim += value;
            else rightTrim -= value;
            rightTrim = constrain(rightTrim, -50, 50);
          }
          
          updateSpeeds();
          printStatus();
        }
      }
      else if (cmd == "P" || cmd == "p") {
        printStatus();
      }
    }
  }
}

// ===== CẬP NHẬT TỐC ĐỘ =====
void updateSpeeds() {
  speedMotorLeft = baseSpeedLeft + leftTrim;
  speedMotorRight = baseSpeedRight + rightTrim;
  
  // Giới hạn tốc độ trong khoảng an toàn
  speedMotorLeft = constrain(speedMotorLeft, 80, 200);
  speedMotorRight = constrain(speedMotorRight, 80, 200);
}

// ===== IN TRẠNG THÁI =====
void printStatus() {
  Serial.println("----- CURRENT SETTINGS -----");
  Serial.print("Left Trim: ");
  Serial.print(leftTrim);
  Serial.print(" → Speed L: ");
  Serial.println(speedMotorLeft);
  
  Serial.print("Right Trim: ");
  Serial.print(rightTrim);
  Serial.print(" → Speed R: ");
  Serial.println(speedMotorRight);
  
  Serial.print("Left - Right = ");
  Serial.println(speedMotorLeft - speedMotorRight);
  Serial.println("------------------------------");
}

// ===== IR FILTER =====
// ===== IR SENSOR WITH DISTANCE ESTIMATION =====
// Thêm biến này đầu code


// Sửa hàm checkIR() thành:
bool checkIR() {
  bool currentIR = (digitalRead(IR_SENSOR_PIN) == LOW);
  
  if (currentIR) {
    if (!irDetected) {
      irDetectedTime = millis();  // Bắt đầu đếm thời gian
      irDetected = true;
    }
    
    // Nếu đã phát hiện đủ lâu
    if (millis() - irDetectedTime > irDelayMs) {
      return true;
    }
  } else {
    irDetected = false;  // Reset nếu mất tín hiệu
  }
  
  return false;
}

// ===== ULTRASONIC FILTER =====
int measureDistance(int trigPin, int echoPin) {
  int total = 0;
  for (int i = 0; i < 3; i++) {
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);

    long duration = pulseIn(echoPin, HIGH, 30000);
    int distance = duration * 0.034 / 2;

    if (distance <= 0 || distance > 400) distance = 400;
    total += distance;
    delay(20);
  }
  return total / 3;
}

// ===== MOTOR =====
void Forward() {
  ledcWrite(PWM_A, speedMotorLeft);   // Motor trái
  ledcWrite(PWM_B, speedMotorRight);  // Motor phải

  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

void Backward() {
  ledcWrite(PWM_A, speedMotorLeft);   // Motor trái
  ledcWrite(PWM_B, speedMotorRight);  // Motor phải

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

// ===== TURN 90 =====
void TurnLeft90() {
  ledcWrite(PWM_A, turnSpeed);
  ledcWrite(PWM_B, turnSpeed);

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);

  delay(turn90Time);
  Stop();
  delay(200);
}

void TurnRight90() {
  ledcWrite(PWM_A, turnSpeed);
  ledcWrite(PWM_B, turnSpeed);

  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);

  delay(turn90Time);
  Stop();
  delay(200);
}

// ===== STOP =====
void Stop() {
  ledcWrite(PWM_A, 0);
  ledcWrite(PWM_B, 0);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}