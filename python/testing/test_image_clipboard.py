import pytest

import f3d

needs_Clip = pytest.mark.skipif(
    not f3d.Engine.get_lib_info().modules.get("Clip"), reason="no Clip module"
)


@needs_Clip
def test_image_clipboard():
    engine = f3d.Engine.create(True)
    img = engine.window.render_to_image()
    img.to_clipboard()
    assert img == f3d.Image.from_clipboard()
