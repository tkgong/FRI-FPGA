# 2026-04-11T19:46:25.385747900
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

