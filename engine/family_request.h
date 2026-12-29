#pragma once
#include "frame.h"
#include "../core/hid_enum.h"

int razer_match(const octans_hid_info_t *h);
int razer_poll(const octans_hid_info_t *h, octans_proto_reading_t *out);
int octans_razer_query_peer(const octans_hid_info_t *info, octans_proto_reading_t *peer);
void octans_proto_build_razer90(uint8_t tx_id, uint8_t cmd_id, uint8_t out91[91]) ;
int octans_proto_parse_razer90_tx(const uint8_t *buf,
                                  size_t len,
                                  uint8_t expected_cmd,
                                  uint8_t expected_tx,
                                  uint8_t *out_status,
                                  uint8_t *out_val) ;
int octans_proto_parse_razer90(const uint8_t *buf,
                               size_t len,
                               uint8_t expected_cmd,
                               uint8_t *out_status,
                               uint8_t *out_val) ;
int octans_proto_razer_status_is_level(uint8_t status) ;
int octans_razer_dual_receiver(const octans_hid_info_t *info) ;
uint8_t octans_razer_next_tx(uint16_t pid, uint8_t *sequence) ;
int octans_razer_charge_first(const octans_hid_info_t *info) ;
int octans_razer_viper_charge(uint8_t state) ;
uint16_t octans_razer_peer_pid(uint16_t receiver, const uint8_t *buf, size_t len, uint8_t tx) ;
