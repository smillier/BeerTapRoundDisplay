#include <config.h>
#include <esp_system.h>

// Each function opens its own handle: the web server and loop() run in
// different tasks, and one closing a shared handle would cut off the other.

String getBeerName()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    String value = preference.getString("beer_name","Undefined");
    preference.end();
    return value;
}

void setBeerName(String value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putString("beer_name",value);
    preference.end();
    
}

float getBeerSg()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    float value = preference.getFloat("beer_Sg",1.0);
    preference.end();
    return value;
}

void setBeerSg(float value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putFloat("beer_Sg",value);
    preference.end();
    
}

float getBeerCapacity()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    float value = preference.getFloat("beer_cap",19.0);
    preference.end();
    return value;
}

void setBeerCapacity(float value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putFloat("beer_cap",value);
    preference.end();
}

float getBeerABV()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    float value = preference.getFloat("beer_ABV",0.0);
    preference.end();
    return value;
}

void setBeerABV(float value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putFloat("beer_ABV",value);
    preference.end();    
}

int getBeerIBU()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    int value = preference.getInt("beer_IBU",0);
    preference.end();
    return value;
}
void setBeerIBU(int value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putInt("beer_IBU",value);
    preference.end();    
}


int getBeerEBC()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    int value = preference.getInt("beer_EBC",0);
    preference.end();
    return value;
}

void setBeerEBC(int value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putInt("beer_EBC",value);
    preference.end();    
}

String getApiPassword()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    String value = preference.getString("api_pass","");
    if (value.length() == 0)
    {
        // Never configured (first boot after flashing this version): generate
        // a random per-device password using the ESP32's hardware RNG rather
        // than shipping one fixed default across every device running this
        // firmware. Excludes visually-ambiguous characters (I/l/1, O/0) since
        // this gets read off a Serial console and typed by hand.
        const char charset[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnpqrstuvwxyz23456789";
        char buf[13];
        for (int i = 0; i < 12; i++)
            buf[i] = charset[esp_random() % (sizeof(charset) - 1)];
        buf[12] = '\0';
        value = String(buf);
        preference.putString("api_pass",value);
    }
    preference.end();
    return value;
}

void setApiPassword(String value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putString("api_pass",value);
    preference.end();
}

String getMqttHost()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    String value = preference.getString("mqtt_host","");
    preference.end();
    return value;
}

void setMqttHost(String value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putString("mqtt_host",value);
    preference.end();
}

uint16_t getMqttPort()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    uint16_t value = preference.getUShort("mqtt_port",1883);
    preference.end();
    return value;
}

void setMqttPort(uint16_t value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putUShort("mqtt_port",value);
    preference.end();
}

String getMqttUser()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    String value = preference.getString("mqtt_user","");
    preference.end();
    return value;
}

void setMqttUser(String value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putString("mqtt_user",value);
    preference.end();
}

String getMqttPassword()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    String value = preference.getString("mqtt_pass","");
    preference.end();
    return value;
}

void setMqttPassword(String value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putString("mqtt_pass",value);
    preference.end();
}

#ifdef BLUETOOTH_DISPLAY
String getPairedScaleMac()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    String value = preference.getString("scale_mac","");
    preference.end();
    return value;
}

void setPairedScaleMac(String value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putString("scale_mac",value);
    preference.end();
}
#else
bool isBluetoothMode()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    bool value = preference.getBool("bluetooth",false);
    preference.end();
    return value;
}

void setBluetoothMode(bool value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putBool("bluetooth",value);
    preference.end();
}

bool hasScaleOffset()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    bool value = preference.isKey("scale_off");
    preference.end();
    return value;
}

long getScaleOffset()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    long value = preference.getLong("scale_off",0);
    preference.end();
    return value;
}

void setScaleOffset(long value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putLong("scale_off",value);
    preference.end();
}

float getScaleFactor()
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    float value = preference.getFloat("scale_fac",SCALE_CALIBRATION_FACTOR);
    preference.end();
    return value;
}

void setScaleFactor(float value)
{
    Preferences preference;
    preference.begin("TapDisplay",false);
    preference.putFloat("scale_fac",value);
    preference.end();
}

#endif

String getFileForEBC()
{
    int value = getBeerEBC();   
    if (value >= 0 && value < 10)
        return "NSRM4.bmp";
    if (value >= 10 && value < 20)
        return "NSRM5.bmp";
    if (value >= 20 && value < 30)
        return "NSRM7.bmp";
     if (value >= 30 && value < 40)
        return "NSRM12.bmp";
     if (value >= 40)
        return "NSRM36.bmp";
    return "NSRM4.bmp";
}