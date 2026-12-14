package aozora.powerarmor.design {
    import flash.display.Bitmap;
    import flash.display.Sprite;
    import flash.filters.GlowFilter;

    public final class ArmorProjection extends Sprite {
        [Embed(source="assets/armor-hologram.png")]
        private static const HologramImage:Class;
        private const image:Bitmap = new HologramImage();
        private const glint:Sprite = new Sprite();

        public function ArmorProjection() {
            mouseEnabled = false;
            mouseChildren = false;
            image.smoothing = true;
            image.width = 220;
            image.height = 232;
            image.x = -image.width / 2;
            image.y = -image.height / 2;
            addChild(image);
            glint.graphics.beginFill(0xfff1c7,0.18);
            glint.graphics.drawCircle(0,0,11);
            glint.graphics.endFill();
            glint.graphics.beginFill(0xedc889,0.72);
            glint.graphics.drawCircle(0,0,5.5);
            glint.graphics.endFill();
            glint.graphics.beginFill(0xfff8df,1);
            glint.graphics.drawCircle(0,0,2.5);
            glint.graphics.endFill();
            glint.filters=[new GlowFilter(0xedc889,0.76,9,9,1.2,1)];
            addChild(glint);
        }

        public function setTime(seconds:Number):void {
            image.alpha = 0.91 + 0.09 * Math.sin(seconds * 2.5);
            var angle:Number=seconds * (Math.PI * 2 / 2.8);
            glint.x=Math.cos(angle)*82;
            glint.y=Math.sin(angle)*74;
            glint.alpha=0.38+0.62*(0.5+0.5*Math.sin(seconds*4.2));
        }
    }
}
