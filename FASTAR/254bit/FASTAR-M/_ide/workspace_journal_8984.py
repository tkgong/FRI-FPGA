# 2026-03-30T16:24:15.755958700
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-M")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

vitis.dispose()

