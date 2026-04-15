# 2026-03-30T16:41:56.767829700
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

