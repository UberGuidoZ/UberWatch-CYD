// UberWatch RC5 back: RC4 with the battery moved off its own plug. Units: mm.
// Rear exterior down. Fits the RC4 and RC5 fronts.
part="rear";
L=108.1; W=63.1; bx=(L-93.7)/2; by=(W-55)/2;
wall=1.8; floor=1.6; frontH=20; rearH=12;
lip_height=2.5; button_reduction=lip_height+0.3;
module rounded(l,w,h,r=3){linear_extrude(h) offset(r=r) offset(delta=-r) square([l,w]);}
module post(x,y,h){translate([x,y,floor-.15]) difference(){cylinder(h=h,r=3,$fn=40);translate([0,0,-.1])cylinder(h=h+.2,r=1.35,$fn=32);}}
module port_x(x,y,z,w,h,d){translate([x,y,z])rotate([0,90,0])linear_extrude(d)offset(r=1)offset(delta=-1)square([h,w],center=true);}
module port_y(x,y,z,w,h,d){translate([x,y,z])rotate([-90,0,0])linear_extrude(d)offset(r=1)offset(delta=-1)square([w,h],center=true);}
module front(){difference(){union(){difference(){rounded(L,W,frontH);translate([wall,wall,floor]) rounded(L-2*wall,W-2*wall,frontH,1);translate([(L-65.4)/2+2.75,(W-49.2)/2,-.1])cube([65.4,49.2,2]);} for(x=[bx+3.4,bx+90.2])for(y=[by+3.5,by+51.5])post(x,y,4); } port_x(-1,by+27.9,8.5,14,8,bx+2);port_y(bx+57.5,-1,8.5,18,5,by+2);port_y(bx+24.5,W-wall-1,9,8,6,wall+2);}}
module clip(x,y,w=7,h=7,flip=0,rib=true){translate([x,y,floor-.15])rotate([0,0,flip])union(){cube([w,1.1,h]);translate([0,0,h-1])cube([w,1.8,1]);if(rib)translate([w/2-.6,-1.5,0])cube([1.2,1.6,h*.75]);}}
// RC2 Adafruit 4227: nominal 30 x 20 mm capsule, long axis along Y.
// RC1 grille and pocket center (91,32.2) unchanged. Wire exit is +Y.
// RC2B: restore tapered retaining lips. The original RC2 T-support height stays fixed.
// Clip placement is referenced to its inside contact-face midpoint.
speaker_cx=91;
speaker_cy=32.2;
speaker_width=20;
speaker_length=30;
speaker_side_clearance=0.05; // per side: 20.1 mm across straight contact faces
speaker_end_clearance=0.15; // per end, nominal capsule
speaker_support_height=6.65*0.75; // 4.8375 mm above rear plate
speaker_lip_clearance=5.0;        // underside above rear plate
speaker_lip_height=0.6;
speaker_lip_projection=0.5;
speaker_guide_height=speaker_lip_clearance+speaker_lip_height+.15;
speaker_lip_bottom=speaker_lip_clearance+.15;
speaker_guide_thickness=1.1;
speaker_wire_angle=45;

module speaker_guide(p, angle, w=6) {
  // Local +Y points into the speaker pocket; its -Y side carries the original T rib.
  translate([p[0],p[1],floor-.15]) rotate([0,0,angle])
    translate([-w/2,-speaker_guide_thickness,0]) union() {
      cube([w,speaker_guide_thickness,speaker_guide_height]);
      translate([w/2-.6,-1.5,0]) cube([1.2,1.6,speaker_support_height]);
      // Extrude the tapered cross-section along the clip's width.
      // The horizontal underside captures the speaker; the ramp guides insertion.
      rotate([90,0,90]) linear_extrude(height=w)
        polygon([[speaker_guide_thickness-.15,speaker_lip_bottom],
                 [speaker_guide_thickness+speaker_lip_projection,speaker_lip_bottom],
                 [speaker_guide_thickness,speaker_lip_bottom+speaker_lip_height],
                 [speaker_guide_thickness-.15,speaker_lip_bottom+speaker_lip_height]]);
    }
}
module speaker_holder(){
  half_w=speaker_width/2;
  cap_offset=(speaker_length-speaker_width)/2;
  // One centered guide per long side.
  speaker_guide([speaker_cx-half_w-speaker_side_clearance,speaker_cy],270,7);
  speaker_guide([speaker_cx+half_w+speaker_side_clearance,speaker_cy],90,7);
  // Single centered stop opposite the wires.
  speaker_guide([speaker_cx,speaker_cy-speaker_length/2-speaker_end_clearance],0,6);
  // Two tangent guides at the wire-end shoulders, with a clear central wire exit.
  r=half_w+speaker_end_clearance;
  for(sign=[-1,1])
    speaker_guide([speaker_cx+sign*r*sin(speaker_wire_angle),
                   speaker_cy+cap_offset+r*cos(speaker_wire_angle)],
                  180-sign*speaker_wire_angle,6);
}
module slot(x,y,dir){translate([x,y,-.1])rotate([0,0,dir]){translate([-1.8,-2.0,0])cube([.6,8,2]);translate([1.2,-2,0])cube([.6,8,2]);translate([-1.8,-2,0])cube([3.6,.6,2]);}}
// Battery: 605060, 60 x 50 x 6, wires toward +X. Its socket (x=15..23) and the speaker's
// (x=58..66) are on the board's PWR edge, y=4..10, with the plugs going in from the edge.
// RC4 held the battery over them. Here it lies against the lip on the SD side, and the
// wires run in the channel between the PWR side's lip and battery_y.
battery_x=14.5; battery_w=63;       // 60 and room for the wires to turn
battery_y=9.1;                      // the far side is the lip, at 59.8
battery_guide=1.5;
module tab(x,y,l,w){translate([x,y,floor-.15]) rounded(l,w,3,0.6);}
module retaining_walls(){
 // The two ends.
 tab(battery_x-battery_guide,battery_y-battery_guide,battery_guide,9);
 tab(battery_x-battery_guide,45,battery_guide,8);
 tab(battery_x+battery_w,44,battery_guide,8);
 // The PWR side: two legs, open between and beside them for the wires.
 tab(27,battery_y-battery_guide,10,battery_guide);
 tab(60,battery_y-battery_guide,10,battery_guide);
}
module grille(){for(i=[0:6])translate([91,20.8+i*3.8,-.1]) hull(){for(x=[-(i==0||i==6?5:7.5), (i==0||i==6?5:7.5)])translate([x,0,0])cylinder(h=2,r=1,$fn=32);}}
// RC4: bold 3 mm recessed legends, 0.60 mm deep, each at its closed U-slot end.
module button_labels(){
 for(i=[0,1]){
  // B closed end is at Y=6.65; R closed end is at Y=10.65.
  // Locate each letter 1.9 mm outward from its own closed end.
  button_y=W-by-50.4;
  label_y=button_y+(i==0?-2-1.9:2+1.9);
  translate([bx+(i==0?75.3:79.9),label_y,-.05])
    mirror([0,1,0])rotate([0,0,90])linear_extrude(.65)
      text(i==0?"B":"R",size=3.0,font="Liberation Sans:style=Bold",halign="center",valign="center");
 }
}
// RC4: B moved to the closed end; avatar and wordmark remain black.
// part="rear" exports the red lid (UberWatch_RC5_Rear-BASE.stl),
// part="brand" the co-registered black inlays (UberWatch_RC5_Rear-LOGO.stl).
// part="logo" and part="wordmark" export the individual black regions.
// part="combined" exports assembled volume for validation only (no colors).
// The logo and red lid meet exactly at a shared interface.
brand_depth=0.6;
brand_center_u=66;
brand_logo_y=37.5;
brand_text_y=14.4;
module logo_profile(){
  translate([L-brand_center_u,brand_logo_y])
    mirror([1,0,0]) import("UberGuidoZ_silhouette.svg",center=true);
}
module black_logo(){
  linear_extrude(brand_depth) logo_profile();
}
module black_wordmark(){
  translate([L-brand_center_u,brand_text_y,0])
    mirror([1,0,0]) linear_extrude(brand_depth)
      import("UberWatch_Orbitron_engraving.svg",center=true);
}
module black_branding(){
  black_logo();
  black_wordmark();
}
module uberwatch_branding(){
  // Same red pocket geometry as RC3C; the wordmark is now filled black.
  translate([L-brand_center_u,brand_text_y,-.05])
    mirror([1,0,0]) linear_extrude(brand_depth+.05)
      import("UberWatch_Orbitron_engraving.svg",center=true);
  translate([0,0,-.05]) linear_extrude(brand_depth+.05) logo_profile();
}

module rear(){difference(){union(){difference(){rounded(L,W,floor);grille();slot(bx+75.3,W-by-50.4,0);slot(bx+79.9,W-by-50.4,180);} difference(){translate([wall+.25,wall+.25,floor-.1])rounded(L-2*(wall+.25),W-2*(wall+.25),lip_height,1);translate([wall+1.5,wall+1.5,floor-.1])rounded(L-2*(wall+1.5),W-2*(wall+1.5),3,1);} // RC2: five shortened, reinforced speaker guides.
 speaker_holder();
 retaining_walls(); for(x=[bx+3.4,bx+90.2])for(y=[by+3.5,by+51.5])translate([x,y,floor-.1])cylinder(h=3-floor+.1,r=3.5,$fn=64); for(i=[0,1])translate([bx+(i==0?75.3:79.9),W-by-50.4,floor-.05])cylinder(h=(i==0?11.0:10.5)-button_reduction,r=1.1,$fn=32); } for(x=[bx+3.4,bx+90.2])for(y=[by+3.5,by+51.5])translate([x,y,-.1]){cylinder(h=5,r=1.6,$fn=64);cylinder(h=1.6,r1=3.2,r2=1.6,$fn=64);} button_labels(); uberwatch_branding();}}
if(part=="front")front();else if(part=="logo")black_logo();else if(part=="wordmark")black_wordmark();else if(part=="brand")black_branding();else if(part=="combined")union(){rear();black_branding();}else rear();
