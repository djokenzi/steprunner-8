#!/usr/bin/env python3
"""params.json -> ../src/params.h with mpc-vst-plugins' generator. Usage: gen_params_h.py <mpc-vst-plugins>  (run in skin/)"""
import sys
sys.path.insert(0, sys.argv[1] + "/tools"); sys.argv = [sys.argv[0], "vst.json"]
import gen_vst, params, shadow_skin
cfg = gen_vst.load("vst.json"); pl, _ = params.load("params.json")
gen_vst.gen_params(cfg, pl + shadow_skin.popup_params("layout.conf", pl), "../src/params.h")
