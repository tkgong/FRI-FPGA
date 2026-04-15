# 2026-03-27T18:48:17.848023600
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-E")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

vitis.dispose()

