#pragma once
#include <Arduino.h>

struct Config {
  String hostname;
  String gui_name;
  String wifi_ssid;
  String wifi_pass;
  String ap_pass;
  bool wifi_power_save;

  String smtp_host;
  int smtp_port;
  String smtp_email;
  String smtp_password;

  String recipients;
  String subject;
  String body;
  bool mail_attach_image;

  String ntfy_url;
  String history_ntfy_url;
  bool ntfy_attach_image;
  bool telegram_enabled;
  bool telegram_attach_image;
  bool telegram_commands;
  String telegram_token;
  String telegram_chat_id;

  String web_user;
  String web_pass;

  int trigger_set_pin;
  int trigger_reset_pin;
  int trigger_in3_pin;
  bool trigger_set_active_high;
  bool trigger_reset_active_high;
  bool trigger_in3_active_high;
  bool trigger_set_contact_nc;
  bool trigger_in3_contact_nc;
  String trigger_in2_name;
  String trigger_in3_name;
  String trigger_in2_symbol;
  String trigger_in3_symbol;
  int output_pin;
  int status_led_pin;
  bool reset_on_mail;
  bool output_blink;
  bool face_detect_enabled;
  int face_detect_cooldown_s;
  bool face_detect_confirm2;
  int face_detect_channels;
  bool camera_vflip;
  bool camera_hmirror;
  int camera_rotation;
  bool ap_disable_on_wifi;
  bool ntp_enabled;
  String ntp_server;
  String timezone;

  bool temp_enabled;
  int temp_pin;
  String temp_name;
  bool temp_low_enabled;
  float temp_low_c;
  bool temp_high_enabled;
  float temp_high_c;
  float temp_hyst_c;
  int temp_delay_s;
};

class ConfigManager {
public:
  static const char *defaultApPassword() { return "12345678"; }
  static const char *defaultWebPassword() { return "feuerwehr123"; }
  static bool requiresWebPasswordChange(const Config &cfg);
  static bool validateNewWebPassword(const String &password, const String &confirmation, String &error);
  static bool load(Config &cfg);
  static bool save(const Config &cfg);
  static bool validate(const Config &cfg, String &error);
  static void factoryReset();

private:
  static bool loadJSON(Config &cfg);
  static bool loadJSONFile(Config &cfg, const char *path);
  static bool saveJSON(const Config &cfg);

  static bool loadXML(Config &cfg);
  static bool loadXMLFile(Config &cfg, const char *path);
  static bool saveXML(const Config &cfg);

  static bool getTag(const char *xml, const char *tag, String &out);
};