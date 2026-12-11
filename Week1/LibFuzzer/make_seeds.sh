#!/usr/bin/env bash
# Creates a small seed corpus of VALID packets that do not trigger any bug.
# Packet layout: A5 <type> <len> <payload...>
mkdir -p seeds
printf '\xa5\x01\x05hello'                                  > seeds/name.bin     # name "hello"
printf '\xa5\x02\x01O\xa5\x02\x02W\x07\xa5\x02\x01C'        > seeds/session.bin  # open, write, close
printf '\xa5\x03\x05\x08abcd'                               > seeds/record.bin   # capacity 8, 4 bytes
