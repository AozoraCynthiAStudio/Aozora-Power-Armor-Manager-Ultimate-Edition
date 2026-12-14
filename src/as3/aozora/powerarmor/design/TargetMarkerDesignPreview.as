package aozora.powerarmor.design {
    import flash.display.Sprite;
    import flash.text.TextField;
    import flash.text.TextFormat;

    public class TargetMarkerDesignPreview extends Sprite {
        private const GREEN:uint=0x9AC98A;
        private const IVORY:uint=0xE0E1CB;
        private const MUTED:uint=0xAEB7A4;
        private var styles:Array=[
            {id:TargetMarkerIcon.C1,title:"C-1  Segmented Ring",detail:"Broken arcs, small center focus"},
            {id:TargetMarkerIcon.C2,title:"C-2  Prism Frame",detail:"Soft rounded corners, fine locator points"},
            {id:TargetMarkerIcon.C3,title:"C-3  Scan Projection",detail:"Broad curved scan band, continuous motion"}
        ];

        public function TargetMarkerDesignPreview() {
            graphics.beginFill(0x111711);graphics.drawRect(0,0,1440,820);graphics.endFill();
            label("AOZORA  /  POWER ARMOR TARGET MARKER STUDY",46,30,1050,20,13,GREEN,true);
            label("Three continuous marker concepts",46,59,980,44,32,IVORY,true);
            label("One center anchor · always visible while selected · subtle motion",48,108,1040,25,16,MUTED,false);
            for(var i:int=0;i<styles.length;i++)drawCard(i);
            label("Vector-only Scaleform prototypes · target recognition and warehouse behavior are not included",48,778,1320,24,14,MUTED,false);
        }

        private function drawCard(index:int):void {
            var item:Object=styles[index];
            var x:Number=46+index*456;
            var card:Sprite=new Sprite();
            card.graphics.beginFill(0x192119,0.95);
            card.graphics.lineStyle(1,0x465440,1);
            card.graphics.drawRoundRect(x,158,430,590,8,8);
            card.graphics.endFill();addChild(card);
            label(item.title,x+22,180,386,32,21,IVORY,true);
            label(item.detail,x+22,220,386,38,14,MUTED,false);
            var marker:TargetMarkerIcon=new TargetMarkerIcon(item.id);
            marker.x=x+215;marker.y=425;marker.scaleX=1.55;marker.scaleY=1.55;
            card.addChild(marker);
            card.graphics.lineStyle(1,0x344333,1);
            card.graphics.moveTo(x+24,540);card.graphics.lineTo(x+406,540);
            label("CONTINUOUS · CENTER-ANCHORED · PHOSPHOR GREEN",x+24,558,382,24,12,GREEN,true);
            label(index==2?"More expressive scan; compare its visual weight":"A steady, lightweight selection marker",
                x+24,596,382,44,14,MUTED,false);
        }

        private function label(value:String,x:Number,y:Number,w:Number,h:Number,size:int,
            color:uint,bold:Boolean):void {
            var field:TextField=new TextField();
            field.x=x;field.y=y;field.width=w;field.height=h;
            field.selectable=false;field.mouseEnabled=false;
            field.defaultTextFormat=new TextFormat("$MAIN_Font",size,color,bold);
            field.text=value;addChild(field);
        }
    }
}
