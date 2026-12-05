import app.f3d.F3D.*;

public class TestImageClipboard {

  public static void main(String[] args) {
    Engine.autoloadPlugins();

    Engine engine = Engine.create(true);
    Image img = null;
    Image fromClipboard = null;
    try {
      img = engine.getWindow().renderToImage();
      img.toClipboard();
      fromClipboard = Image.fromClipboard();
      if (!img.equals(fromClipboard)) {
        throw new RuntimeException("Clipboard image does not match the rendered image");
      }
    } finally {
      if (fromClipboard != null) {
        fromClipboard.delete();
      }
      if (img != null) {
        img.delete();
      }
      engine.close();
    }
  }
}
