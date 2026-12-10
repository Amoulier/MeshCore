#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "../../src/helpers/CompanionNodePrefs.h"

class ReplayStream : public Stream {
  const char* _text;
  int _pos = 0;
  int _len;

public:
  explicit ReplayStream(const char* text) : _text(text), _len(strlen(text)) { }

  int available() override { return _len - _pos; }
  int read() override { return _pos < _len ? _text[_pos++] : -1; }
  int peek() override { return _pos < _len ? _text[_pos] : -1; }
};

class CaptureStream : public Stream {
  std::string _text;

  size_t emit(long long value) {
    char text[24];
    int length = snprintf(text, sizeof(text), "%lld", value);
    return write(reinterpret_cast<const uint8_t*>(text), length);
  }

public:
  size_t write(uint8_t value) override {
    _text.push_back(static_cast<char>(value));
    return 1;
  }

  size_t write(const uint8_t* buffer, size_t size) override {
    _text.append(reinterpret_cast<const char*>(buffer), size);
    return size;
  }

  size_t print(unsigned char value, int = DEC) override { return emit(value); }
  size_t print(int value, int = DEC) override { return emit(value); }
  size_t print(unsigned int value, int = DEC) override { return emit(value); }
  size_t print(long value, int = DEC) override { return emit(value); }
  size_t print(unsigned long value, int = DEC) override { return emit(value); }
  size_t print(long long value, int = DEC) override { return emit(value); }
  size_t print(unsigned long long value, int = DEC) override { return emit(value); }

  size_t print(double value, int precision = 2) override {
    char text[64];
    int length = snprintf(text, sizeof(text), "%.*f", precision, value);
    return write(reinterpret_cast<const uint8_t *>(text), length);
  }

  const std::string& text() const { return _text; }
};

#if 0
// Re-enable test once we can SET fem_ values in companion
TEST(CompanionNodePrefs, RxGainSettingsRoundTripIndependently) {
  NodePrefs saved;
  saved.rx_boosted_gain = 0;
  saved.radio_fem_rxgain = 1;
  saved.radio_fem_txgain = 0;

  CaptureStream output;
  ASSERT_TRUE(saved.saveSerial(output));
  EXPECT_NE(std::string::npos, output.text().find("rxgain:0"));
  EXPECT_NE(std::string::npos, output.text().find("fem_rxgain:1"));
  EXPECT_NE(std::string::npos, output.text().find("fem_txgain:0"));

  ReplayStream input("{radio:{rxgain:1,fem_rxgain:0,fem_txgain:1}}");
  NodePrefs loaded;
  loaded.rx_boosted_gain = 0;
  loaded.radio_fem_rxgain = 1;
  loaded.radio_fem_txgain = 0;

  ASSERT_TRUE(loaded.loadSerial(input));
  EXPECT_EQ(1, loaded.rx_boosted_gain);
  EXPECT_EQ(0, loaded.radio_fem_rxgain);
  EXPECT_EQ(1, loaded.radio_fem_txgain);
}
#endif

#ifdef MUZI_BASE_SUPERIO
// Radio CLI is outside the serializer exercised here; unexpected access fails.
bool CommonRadioPrefs::setByKey(const char *, const char *) {
  ADD_FAILURE() << "Unexpected radio CLI write during preference serialization";
  return false;
}
bool CommonRadioPrefs::getByKey(const char *, char *, size_t) {
  ADD_FAILURE() << "Unexpected radio CLI read during preference serialization";
  return false;
}

TEST(SuperbaseNodePrefs, RetainsPreviousReleaseSettings) {
  ReplayStream input(
      "{name:\"SuperBase\",gps:{en:0,int:17,adv_loc:1},comp:{buzz_mode:4,ble_en:0,led_en:0,pin:654321}}");
  NodePrefs prefs;
  ASSERT_TRUE(prefs.loadSerial(input));
  EXPECT_STREQ("SuperBase", prefs.node_name);
  EXPECT_EQ(4, prefs.superbase_buzzer_mode);
  EXPECT_EQ(0, prefs.superbase_ble_enabled);
  EXPECT_EQ(0, prefs.superbase_leds_enabled);
  EXPECT_EQ(654321U, prefs.ble_pin);
  EXPECT_EQ(17U, prefs.gps_interval);
  EXPECT_EQ(0U, prefs.gps_period);
  EXPECT_EQ(1, prefs.advert_loc_policy);
  CaptureStream output;
  ASSERT_TRUE(prefs.saveSerial(output));
  ReplayStream saved(output.text().c_str());
  NodePrefs loaded;
  ASSERT_TRUE(loaded.loadSerial(saved));
  EXPECT_EQ(prefs.superbase_buzzer_mode, loaded.superbase_buzzer_mode);
  EXPECT_EQ(prefs.superbase_ble_enabled, loaded.superbase_ble_enabled);
  EXPECT_EQ(prefs.superbase_leds_enabled, loaded.superbase_leds_enabled);
  EXPECT_EQ(prefs.ble_pin, loaded.ble_pin);
  EXPECT_EQ(prefs.gps_interval, loaded.gps_interval);
}

TEST(SuperbaseNodePrefs, MissingCustomKeysUseCompatibleDefaults) {
  ReplayStream input("{name:\"Existing node\",comp:{pin:654321},gps:{en:1}}");
  NodePrefs prefs;
  ASSERT_TRUE(prefs.loadSerial(input));
  EXPECT_EQ(0, prefs.superbase_buzzer_mode);
  EXPECT_EQ(1, prefs.superbase_ble_enabled);
  EXPECT_EQ(1, prefs.superbase_leds_enabled);
  EXPECT_EQ(1, prefs.gps_enabled);
}
#endif

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
