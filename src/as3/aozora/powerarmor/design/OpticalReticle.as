package aozora.powerarmor.design {
    import flash.display.Graphics;
    import flash.display.Sprite;

    public final class OpticalReticle extends Sprite {
        private const brackets:Sprite = new Sprite();

        public function OpticalReticle() {
            mouseEnabled = false;
            mouseChildren = false;
            addChild(brackets);
            drawBrackets(brackets.graphics, 5.4, 0x162426);
            drawBrackets(brackets.graphics, 3.0, 0xB8EBE4);
            graphics.lineStyle(1.5, 0x172527);
            graphics.beginFill(0xEEF2EC);
            graphics.moveTo(0, -2.5);
            graphics.lineTo(2.5, 0);
            graphics.lineTo(0, 2.5);
            graphics.lineTo(-2.5, 0);
            graphics.lineTo(0, -2.5);
            graphics.endFill();
        }

        public function setDistance(meters:Number):void {
            scaleX = scaleY = 1.7 - 0.35 * Math.max(0, Math.min(1, (meters - 3.9) / 2.6));
        }

        public function setTime(seconds:Number):void {
            var breath:Number = 0.5 - 0.5 * Math.cos(seconds * 2 * Math.PI / 2.4);
            brackets.alpha = 0.87 + 0.13 * breath;
            brackets.scaleX = brackets.scaleY = 1 + 0.06 * breath;
        }

        private function drawBrackets(pen:Graphics, width:Number, color:uint):void {
            pen.lineStyle(width, color);
            pen.moveTo(-6, -7);
            pen.lineTo(-9.5, -3.5);
            pen.lineTo(-9.5, 3.5);
            pen.lineTo(-6, 7);
            pen.moveTo(6, -7);
            pen.lineTo(9.5, -3.5);
            pen.lineTo(9.5, 3.5);
            pen.lineTo(6, 7);
        }
    }
}
