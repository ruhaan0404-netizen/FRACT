// parser.h - interface of the packet-stream parser (the fuzzing target).
#pragma once
#include <cstddef>
#include <cstdint>

// Parses a stream of packets and returns how many were handled.
// Packet layout:  [0xA5 magic][type][len][len bytes of payload]
int parse_stream(const uint8_t* data, size_t size);
