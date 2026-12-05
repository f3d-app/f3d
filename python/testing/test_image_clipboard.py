import pytest
import f3d


def test_image_clipboard():
    engine = f3d.Engine.create(True)
    img = engine.window.render_to_image()
    try:
        img.to_clipboard()
    except RuntimeError as error:
        if "not available" in str(error):
            pytest.skip("no clipboard module")
        raise
    assert img == f3d.Image.from_clipboard()
