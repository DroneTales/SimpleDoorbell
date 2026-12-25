// ESP32C3FN4 SuperMini Board
// =====================================================================================
// Arduino IDE settings:
//   - Board: ESP32C3 Dev Module
//   - ESP CDC On Boot: Enabled
//   - CPU Frequency: 80MHz (WiFi)
//   - Core Debug Level: None
//   - Erase All Flash Before Sketch Upload: Disabled
//   - Flash frequency: 80Mhz
//   - Flash Mode: QIO
//   - Flash Size: 4MB (32Mb)
//   - JTAG Adapter: Disabled
//   - Partition Scheme: No FS 4MB (2MB APP x2)
//   - Upload Speed: 921600
//   - Zigbee Mode: Disabled
//   - Programmer: Esptool
// =====================================================================================

#include <HomeSpan.h>
#include <SpanRollback.h>


/**************************************************************************************/
/*                                  Firmware version                                  */

const char* const FIRMWARE_VERSION = "1.0.4.0";

/**************************************************************************************/


/**************************************************************************************/
/*                                  Pins definition                                   */

// HomeSpan status LED pin.
#define STATUS_LED_PIN      GPIO_NUM_8
// HomeSpan control button pin.
#define CONTROL_PIN         GPIO_NUM_9

// The doorbell button input pin (radio signal)
#define BELL_BUTTON_PIN     GPIO_NUM_3
// The doorbell signal pin (wired to the sound chip)
#define BELL_SIGNAL_PIN     GPIO_NUM_10

/**************************************************************************************/


/**************************************************************************************/
/*                            Doorbell hardware  constants                            */

// The doorbell button signal duration in milliseconds.
constexpr uint32_t BELL_BUTTON_SIGNAL_DURATION = 500;
// The doorbell play signal duration in milliseconds.
constexpr uint32_t BELL_SIGNAL_DURATION = 250;

/**************************************************************************************/


/**************************************************************************************/
/*                                  Global variables                                  */

// The doorbell sound enabling flag. True if the doorbell sound is enabled. False if
// the doorbell sound is disabled.
volatile bool SoundEnabled = true;
// The doorbell ringing state. True if the ring signal was received. False otherwise.
volatile bool IsRinging = false;

// The doorbell signal processing task handle.
TaskHandle_t DoorbellSignalTaskHandle = nullptr;

// The doorbell event object.
SpanCharacteristic* DoorbellEvent = nullptr;

/**************************************************************************************/


/**************************************************************************************/
/*                                  Doorbell service                                  */

struct Doorbell : Service::Doorbell
{
    Doorbell() : Service::Doorbell()
    {
        DoorbellEvent = new Characteristic::ProgrammableSwitchEvent();
    }
};

/**************************************************************************************/


/**************************************************************************************/
/*                             Virtual Doorbell switches                              */

struct DoorbellSwitch : Service::Switch
{
    SpanCharacteristic* Switch;
    
    DoorbellSwitch() : Service::Switch()
    {
        // Default is false (bell is turned off) and we store current value in NVS.
        Switch = new Characteristic::On(false, true);
        // Get the current state.
        SoundEnabled = Switch->getVal();
    }
    
    bool update()
    {
        // Get the current switch state and store it in the global flag.
        SoundEnabled = Switch->getNewVal();
        return true;
    }
};

/**************************************************************************************/


/**************************************************************************************/
/*                              Doorbell signal interrupt                             */

void IRAM_ATTR RingInterrupt()
{
    // The previous level state. True if the previous level was HIGH. False - if LOW.
    static bool WasHigh = false;
    // Last time when level changed from LOW to HIGH.
    static uint32_t LastMillis = 0;

    // Exit immediately if the ringing flag was already set.
    if (IsRinging)
        return;

    // Read the ring signal pin.
    bool NowHigh = (digitalRead(BELL_BUTTON_PIN) == HIGH);

    // If the current level is HIGH and the previous was LOW
    // (the level changed from LOW to HIGH)...
    if (NowHigh && !WasHigh)
    {
        // Set previous state to the current one (HIGH).
        WasHigh = true;
        // Remember time when level changed to high.
        LastMillis = millis();
        // Exit from ISR as we need to wait when it downs from HIGH to LOW.
        return;
    }

    // If the previous level was HIGH and the current is LOW
    // (the level changed from HIGH to LOW)...
    if (WasHigh && !NowHigh)
    {
        // Reset the previous state to the current one (LOW).
        WasHigh = false;
        // Now calculate the pulse duration and if it looks like bell signal
        // duration set the ringing flag.
        uint32_t CurrentMillis = millis(); // We need this to be able to use unsigned values.
        // Set ringing flag if pulse duration is correct.
        IsRinging = ((CurrentMillis - LastMillis) >= BELL_BUTTON_SIGNAL_DURATION);
        if (IsRinging && DoorbellSignalTaskHandle != nullptr)
            // Notify signal task about new event.
            xTaskNotifyFromISR(DoorbellSignalTaskHandle, 0, eNoAction, NULL);
    }
}

/**************************************************************************************/


/**************************************************************************************/
/*                                     Ring  task                                     */

// Doorbell signal processing task function.
void DoorbellSignalTask(void* pvParameters)
{
    while (true)
    {
        xTaskNotifyWait(0, 0, nullptr, portMAX_DELAY);

        // Once a notification is received and the doorbell sound is enabled, we can
        // play the doorbell sound.
        if (SoundEnabled)
        {
            digitalWrite(BELL_SIGNAL_PIN, HIGH);
            delay(BELL_SIGNAL_DURATION);
            digitalWrite(BELL_SIGNAL_PIN, LOW);
        }
    }
}

/**************************************************************************************/


/**************************************************************************************/
/*                                OTA helper functions                                */

bool IsOtaPending()
{
    const esp_partition_t* Running = esp_ota_get_running_partition();
    esp_ota_img_states_t State;
    return (Running != nullptr &&
           esp_ota_get_state_partition(Running, &State) == ESP_OK &&
           State == ESP_OTA_IMG_PENDING_VERIFY);
}

void MarkOtaValid()
{
    homeSpan.markSketchOK();
}

void Reboot()
{
    Serial.flush();
    delay(100);
    ESP.restart();
}

/**************************************************************************************/


/**************************************************************************************/
/*                                 Arduino  functions                                 */

// Arduino initialization routine.
void setup()
{
    // Initialize debug UART.
    Serial.begin(115200);
    
    // Initialize pins door bell pins.
    pinMode(BELL_SIGNAL_PIN, OUTPUT);
    pinMode(BELL_BUTTON_PIN, INPUT_PULLDOWN);
    digitalWrite(BELL_SIGNAL_PIN, LOW);

    // Initialize HomeSpan pins
    pinMode(CONTROL_PIN, INPUT);
    pinMode(STATUS_LED_PIN, OUTPUT);
    digitalWrite(STATUS_LED_PIN, HIGH);

    // Initialize HomeSpan.
    homeSpan.setControlPin(CONTROL_PIN);
    homeSpan.setStatusPin(STATUS_LED_PIN);
    homeSpan.setPairingCode("51234594");
    homeSpan.setSketchVersion(FIRMWARE_VERSION);
    homeSpan.setPollingCallback(MarkOtaValid);
    homeSpan.enableOTA();
    homeSpan.begin(Category::Bridges, "DroneTales Simple Doorbell Bridge", "Doorbell");

    // Build device's serial number.
    char Sn[24];
    snprintf(Sn, 24, "DRONETALES-%llX", ESP.getEfuseMac());

    // Configure the Bridge accessory. We do not need to add name as it is taken
    // from the begin() method.
    new SpanAccessory();
    new Service::AccessoryInformation();
    new Characteristic::Identify();
    new Characteristic::Manufacturer("DroneTales");
    new Characteristic::SerialNumber(Sn);
    new Characteristic::Model("DroneTales Simple Doorbell");
    new Characteristic::FirmwareRevision(FIRMWARE_VERSION);
    
    // Configure doorbell.
    new SpanAccessory();
    new Service::AccessoryInformation();
    new Characteristic::Identify();
    new Characteristic::Manufacturer("DroneTales");
    new Characteristic::SerialNumber(Sn);
    new Characteristic::Model("DroneTales Simple Doorbell");
    new Characteristic::FirmwareRevision(FIRMWARE_VERSION);
    new Characteristic::Name("Simple Doorbell");
    new Doorbell();
    
    // Configure doorbell switch.
    new SpanAccessory();
    new Service::AccessoryInformation();
    new Characteristic::Identify();
    new Characteristic::Manufacturer("DroneTales");
    new Characteristic::SerialNumber(Sn);
    new Characteristic::Model("DroneTales Simple Doorbell");
    new Characteristic::FirmwareRevision(FIRMWARE_VERSION);
    new Characteristic::Name("Simple Doorbell Sound Switch");
    new DoorbellSwitch();

    // Create and start the doorbell signal processing task.
    BaseType_t Res = xTaskCreate(DoorbellSignalTask, "Doorbell Signal Task",
        2048, nullptr, tskIDLE_PRIORITY + 1, &DoorbellSignalTaskHandle);
    if (Res != pdPASS)
    {
        Serial.println("Failed to create doorbell task");
        // Reboot only if OTA is pending to rollback to previous
        // firmware.
        if (IsOtaPending())
            Reboot();
    }
    
    // Keep the interrupt attached even if the task was not created:
    // the ISR still sets IsRinging, so HomeKit gets the event; only the
    // local chime is skipped.
    attachInterrupt(BELL_BUTTON_PIN, RingInterrupt, CHANGE);
}

// Arduino main loop.
void loop()
{
    // If ring was detected and notification is enabled...
    if (IsRinging)
    {
        // Notify HomeKit about doorbell ring.
        DoorbellEvent->setVal(SpanButton::SINGLE);
        // Reset flag so we can process next event.
        IsRinging = false;
    }

    // Now process the HomeSpan messages.
    homeSpan.poll();
}

/**************************************************************************************/
