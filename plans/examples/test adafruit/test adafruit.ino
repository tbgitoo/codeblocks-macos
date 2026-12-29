#include <Adafruit_CircuitPlayground.h>
#include <string.h>

// Timing
unsigned long lastPrint = 0;
unsigned long lastLED = 0;

// LED animation
const unsigned long ledInterval = 200;
int currentLED = 0;

// Serial command buffer
char buffer[32];
size_t pos = 0;

void setup()
{
    Serial.begin(9600);

    CircuitPlayground.begin();
    CircuitPlayground.setBrightness(30);

    CircuitPlayground.clearPixels();
}

void loop()
{
    unsigned long now = millis();

    // ----------------------------------------
    // 1. Nonblocking LED animation
    // ----------------------------------------

    if (now - lastLED >= ledInterval)
    {
        lastLED = now;

        CircuitPlayground.clearPixels();

        CircuitPlayground.setPixelColor(
            currentLED,
            255, 0, 0
        );

        currentLED = (currentLED + 1) % 10;
    }

    // ----------------------------------------
    // 2. Read incoming serial commands
    // ----------------------------------------

    while (Serial.available() > 0)
    {
        char c = Serial.read();

        if (c == '\n')
        {
            buffer[pos] = '\0';

            if (strcmp(buffer, "ping") == 0)
            {
                Serial.println("pong");
            }

            pos = 0;
        }
        else if (c != '\r')
        {
            if (pos < sizeof(buffer) - 1)
            {
                buffer[pos++] = c;
            }
            else
            {
                // Prevent buffer overflow
                pos = 0;
            }
        }
    }

    // ----------------------------------------
    // 3. Periodic Hello World output
    // ----------------------------------------

    if (now - lastPrint >= 1000)
    {
        lastPrint = now;

        Serial.println("Hello World");
    }
}
