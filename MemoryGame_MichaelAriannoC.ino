#include <EEPROM.h>

#define BTN_RED 2
#define BTN_GREEN 3
#define BTN_YELLOW 4
#define LED_RED 8
#define LED_GREEN 9
#define LED_YELLOW 10
#define BUZZER 12

#define MAX_LEVEL 10
#define MAX_LENGTH 12
#define DEBOUNCE_TIME 30
#define GAP_TIME 100

enum GameState {
  NEW_GAME,
  SHOW_SEQUENCE,
  PLAYER_INPUT,
  NEXT_LEVEL,
  GAME_OVER,
  GAME_WIN
};

GameState state = NEW_GAME;

int buttonPins[3] = {BTN_RED, BTN_GREEN, BTN_YELLOW};
int ledPins[3] = {LED_RED, LED_GREEN, LED_YELLOW};
int notes[3] = {262, 330, 392};

int sequence[MAX_LENGTH];
int sequenceLength = 0;
int level = 1;
int playerStep = 0;
int highScore = 0;

int playIndex = 0;
bool noteIsOn = false;
bool waitBeforePlay = false;
unsigned long playTimer = 0;

int lastReading[3] = {HIGH, HIGH, HIGH};
int buttonState[3] = {HIGH, HIGH, HIGH};
unsigned long lastDebounceTime[3] = {0, 0, 0};
bool waitForRelease = true;

unsigned long stateTimer = 0;
unsigned long flashTimer = 0;
bool flashOn = false;
bool feedbackOn = false;
unsigned long feedbackTimer = 0;

void setup() {
  Serial.begin(9600);
  for (int i = 0; i < 3; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
    pinMode(ledPins[i], OUTPUT);
    digitalWrite(ledPins[i], LOW);
  }
  pinMode(BUZZER, OUTPUT);
  randomSeed(analogRead(A0));
  loadHighScore();
}

void loop() {
  unsigned long now = millis();

  updateButtons(now);

  if (feedbackOn == true && now - feedbackTimer >= 150) {
    noTone(BUZZER);
    allLeds(LOW);
    feedbackOn = false;
  }

  if (state == NEW_GAME) {
    generateSequence();
    Serial.println("Starting new game, level 1");
    startShowing(now);
  }
  else if (state == SHOW_SEQUENCE) {
    bool done = playSequence(now);
    if (done == true) {
      playerStep = 0;
      waitForRelease = true;
      state = PLAYER_INPUT;
    }
  }
  else if (state == PLAYER_INPUT) {
    int input = readUserInput();
    if (input != -1) {
      evaluate(input, now);
    }
  }
  else if (state == NEXT_LEVEL) {
    if (now - stateTimer >= 700) {
      startShowing(now);
    }
  }
  else if (state == GAME_OVER) {
    if (now - stateTimer >= 900) {
      noTone(BUZZER);
      allLeds(LOW);
      state = NEW_GAME;
    }
    else if (now - flashTimer >= 150) {
      flashOn = !flashOn;
      if (flashOn) {
        allLeds(HIGH);
      } else {
        allLeds(LOW);
      }
      flashTimer = now;
    }
  }
  else if (state == GAME_WIN) {
    if (now - stateTimer >= 1500) {
      allLeds(LOW);
      state = NEW_GAME;
    }
  }
}

void allLeds(int value) {
  for (int i = 0; i < 3; i++) {
    digitalWrite(ledPins[i], value);
  }
}

void turnOnNote(int n) {
  allLeds(LOW);
  digitalWrite(ledPins[n], HIGH);
  tone(BUZZER, notes[n]);
}

int getNoteLength() {
  int len = 400 - 20 * (level - 1);
  if (len < 200) {
    len = 200;
  }
  return len;
}

void generateSequence() {
  level = 1;
  sequenceLength = 3;
  for (int i = 0; i < sequenceLength; i++) {
    sequence[i] = random(0, 3);
  }
}

void addNote() {
  if (sequenceLength < MAX_LENGTH) {
    sequence[sequenceLength] = random(0, 3);
    sequenceLength++;
  }
}

void startShowing(unsigned long now) {
  noTone(BUZZER);
  allLeds(LOW);
  feedbackOn = false;
  playIndex = 0;
  noteIsOn = false;
  waitBeforePlay = true;
  playTimer = now;
  state = SHOW_SEQUENCE;
}

bool playSequence(unsigned long now) {
  if (waitBeforePlay == true) {
    if (now - playTimer >= 600) {
      waitBeforePlay = false;
      turnOnNote(sequence[playIndex]);
      noteIsOn = true;
      playTimer = now;
    }
    return false;
  }

  if (noteIsOn == true) {
    if (now - playTimer >= getNoteLength()) {
      noTone(BUZZER);
      allLeds(LOW);
      noteIsOn = false;
      playIndex++;
      playTimer = now;
    }
  }
  else {
    if (now - playTimer >= GAP_TIME) {
      if (playIndex >= sequenceLength) {
        return true;
      }
      turnOnNote(sequence[playIndex]);
      noteIsOn = true;
      playTimer = now;
    }
  }
  return false;
}

void updateButtons(unsigned long now) {
  for (int i = 0; i < 3; i++) {
    int reading = digitalRead(buttonPins[i]);
    if (reading != lastReading[i]) {
      lastDebounceTime[i] = now;
    }
    if (now - lastDebounceTime[i] >= DEBOUNCE_TIME) {
      buttonState[i] = reading;
    }
    lastReading[i] = reading;
  }
}

int readUserInput() {
  int pressedCount = 0;
  int pressedButton = -1;

  for (int i = 0; i < 3; i++) {
    if (buttonState[i] == LOW) {
      pressedCount++;
      pressedButton = i;
    }
  }

  if (pressedCount > 1) {
    waitForRelease = true;
    return 99;
  }

  if (waitForRelease == true) {
    if (pressedCount == 0) {
      waitForRelease = false;
    }
    return -1;
  }

  if (pressedCount == 1) {
    waitForRelease = true;
    return pressedButton;
  }

  return -1;
}

void evaluate(int input, unsigned long now) {
  if (playerStep >= sequenceLength) {
    return;
  }

  if (input == 99 || input != sequence[playerStep]) {
    Serial.print("Wrong! Failed at level ");
    Serial.println(level);
    updateHighScore(level);
    feedbackOn = false;
    tone(BUZZER, 150);
    allLeds(HIGH);
    flashOn = true;
    flashTimer = now;
    stateTimer = now;
    state = GAME_OVER;
    return;
  }

  turnOnNote(input);
  feedbackOn = true;
  feedbackTimer = now;
  playerStep++;

  if (playerStep == sequenceLength) {
    if (level == MAX_LEVEL) {
      updateHighScore(level);
      feedbackOn = false;
      allLeds(HIGH);
      tone(BUZZER, 1047, 500);
      stateTimer = now;
      state = GAME_WIN;
      Serial.println("You finished all 10 levels!");
    }
    else {
      level++;
      addNote();
      stateTimer = now;
      state = NEXT_LEVEL;
      Serial.print("Correct! Now level ");
      Serial.println(level);
    }
  }
}

void loadHighScore() {
  int check = EEPROM.read(0);
  int saved = EEPROM.read(1);
  int checksum = EEPROM.read(2);

  if (check == 123 && saved >= 0 && saved <= MAX_LEVEL && checksum == (saved ^ 0x5A)) {
    highScore = saved;
  }
  else {
    Serial.println("EEPROM data invalid, resetting high score");
    highScore = 0;
    saveHighScore(0);
  }

  Serial.print("Highest level reached: ");
  Serial.println(highScore);
}

void saveHighScore(int value) {
  EEPROM.update(0, 123);
  EEPROM.update(1, value);
  EEPROM.update(2, value ^ 0x5A);
}

void updateHighScore(int levelReached) {
  if (levelReached > MAX_LEVEL) {
    levelReached = MAX_LEVEL;
  }
  if (levelReached > highScore) {
    highScore = levelReached;
    saveHighScore(highScore);
    Serial.print("New high score! Level ");
    Serial.println(highScore);
  }
}
