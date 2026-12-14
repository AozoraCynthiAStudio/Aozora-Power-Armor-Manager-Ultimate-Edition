package aozora.powerarmor {
    import flash.display.MovieClip;
    import flash.display.Shape;
    import flash.display.GradientType;
    import flash.geom.Matrix;
    import flash.events.Event;
    import flash.display.StageScaleMode;
    import flash.display.StageAlign;

    public class AozoraDeployPulse extends MovieClip {
        public var BGSCodeObj:Object = {};
        private const edges:Shape = new Shape();
        public function AozoraDeployPulse() {
            mouseEnabled=false;
            mouseChildren=false;
            edges.visible=false;
            addChild(edges);
            BGSCodeObj.ShowFrame=ShowFrame;
            addEventListener(Event.ADDED_TO_STAGE,onStage);
        }
        private function onStage(event:Event):void {
            stage.scaleMode=StageScaleMode.EXACT_FIT;
            stage.align=StageAlign.TOP_LEFT;
        }
        public function ShowFrame(color:uint,frame:int):void {
            if (!stage) return;
            // This matches the authored SWF stage. Scaleform maps it onto the full buffer.
            const w:Number=1280, h:Number=720;
            var t:Number=frame/30;
            var alpha:Number=Math.max(0,1-t)*Math.min(1,.68+10*t);
            var inset:Number=Math.min(w,h)*(.095+.025*t);
            edges.graphics.clear();
            band(0,0,inset,h,0,h/2,inset,h/2,color);
            band(w-inset,0,inset,h,w,h/2,w-inset,h/2,color);
            band(0,0,w,inset,w/2,0,w/2,inset,color);
            band(0,h-inset,w,inset,w/2,h,w/2,h-inset,color);
            edges.visible=true;
            edges.alpha=alpha;
        }
        private function band(x:Number,y:Number,w:Number,h:Number,
                              startX:Number,startY:Number,endX:Number,endY:Number,color:uint):void {
            // Scaleform's linear gradient runs from -819.2 to +819.2 in gradient space.
            var dx:Number=(endX-startX)/1638.4, dy:Number=(endY-startY)/1638.4;
            var m:Matrix=new Matrix(dx,dy,-dy,dx,(startX+endX)/2,(startY+endY)/2);
            edges.graphics.beginGradientFill(GradientType.LINEAR,[color,color,color],[.52,.19,0],[0,67,255],m);
            edges.graphics.drawRect(x,y,w,h);
            edges.graphics.endFill();
        }
    }
}
