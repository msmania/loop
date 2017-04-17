#!/bin/bash
for t in bin/*_test; do
  LD_LIBRARY_PATH=bin $t
done
