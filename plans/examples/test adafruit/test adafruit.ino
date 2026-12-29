#include <Adafruit_CircuitPlayground.h>

unsigned long lastPrint = 0;

void setup()
{
    Serial.begin(9600);

    CircuitPlayground.begin();
    CircuitPlayground.setBrightness(30);
}

void loop()
{
    for (int i = 0; i < 10; i++)
    {
        CircuitPlayground.clearPixels();
        CircuitPlayground.setPixelColor(i, 255, 0, 0);
        delay(200);
    }

    if (millis() - lastPrint >= 1000)
    {
        lastPrint = millis();
        Serial.println("Hello World");
    }
}
