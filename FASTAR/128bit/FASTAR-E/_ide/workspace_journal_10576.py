# 2026-01-16T18:02:39.986298800
import vitis

client = vitis.create_client()
client.set_workspace(path="FAST")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg = client.get_config_file(path="/d:/FASTAR/FAST/hls_component/hls_config.cfg")

cfg.set_value(section="hls", key="clock", value="15ns")

comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="syn.top", value="fri_top")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="13ns")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="15ns")

cfg.set_value(section="hls", key="clock_uncertainty", value="")

cfg.set_value(section="hls", key="clock", value="20ns")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="12ns")

comp.run(operation="SYNTHESIS")

cfg.set_value(section="hls", key="clock", value="15ns")

comp.run(operation="SYNTHESIS")

vitis.dispose()

