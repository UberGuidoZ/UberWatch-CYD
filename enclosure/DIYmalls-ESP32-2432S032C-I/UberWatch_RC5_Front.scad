// UberWatch RC5 front: RC4 plus a window for the status light and the name. Units: mm.
// Print LCD face down, black with white inlays. Matching rear: RC5 (UberWatch_RC5_Rear-R+B).
// part="black" exports UberWatch_RC5_Front-BASE.stl, part="white" the co-registered
// inlays (UberWatch_RC5_Front-WHITE.stl), part="combined" both, to look at only.
part="black";
L=108.1; W=63.1; bx=(L-93.7)/2; by=(W-55)/2;
wall=1.8; floor=1.6; frontH=20; rearH=12;
module rounded(l,w,h,r=3){linear_extrude(h) offset(r=r) offset(delta=-r) square([l,w]);}
module post(x,y,h){translate([x,y,floor-.15]) difference(){cylinder(h=h,r=3,$fn=40);translate([0,0,-.1])cylinder(h=h+.2,r=1.35,$fn=32);}}
module port_x(x,y,z,w,h,d){translate([x,y,z])rotate([0,90,0])linear_extrude(d)offset(r=1)offset(delta=-1)square([h,w],center=true);}
module port_y(x,y,z,w,h,d){translate([x,y,z])rotate([-90,0,0])linear_extrude(d)offset(r=1)offset(delta=-1)square([w,h],center=true);}


// User-adjustable first-fit coordinates based on the existing aligned SWT opening.
// +Y is the exterior switch-side wall. The switch is actuated toward -Y.
pwr_x=bx+24.5;
pwr_z=8; // Z8 fitment jig: lowered contact center by 1 mm
pwr_width=4.6;             // width of integral cantilever
pwr_gap=0.6;
pwr_root=2.4;
pwr_top=11.8;
pwr_flex_thickness=1.2;   // local wall thickness, reduced from 1.8
pwr_tip_y=60.0;           // ABSOLUTE Y of contact face; lower = longer plunger
pwr_pad_width=3.8;
pwr_pad_height=2.2;
pwr_label_size=3.0;
pwr_label_depth=0.6;
pwr_label_x=pwr_x-9.5;

// Extrude any Y/Z profile along X.
module yz_prism(x,w,profile){
  translate([x,0,0]) rotate([90,0,90]) linear_extrude(height=w) polygon(profile);
}
module pwr_slot(){
  // U-shaped separation, open in the print direction at the root.
  for(sign=[-1,1])
    translate([pwr_x+sign*(pwr_width/2+pwr_gap/2)-pwr_gap/2,W-wall-.15,pwr_root])
      cube([pwr_gap,wall+.3,pwr_top-pwr_root+pwr_gap]);
  translate([pwr_x-pwr_width/2-pwr_gap,W-wall-.15,pwr_top])
    cube([pwr_width+2*pwr_gap,wall+.3,pwr_gap]);
  // Thin the tongue on the inside, tapering at its root for flexibility.
  yz_prism(pwr_x-pwr_width/2-.05,pwr_width+.1,
    [[W-wall-.1,pwr_root-.2],[W-wall-.1,pwr_top+.1],
     [W-pwr_flex_thickness,pwr_top+.1],[W-pwr_flex_thickness,pwr_root+1.0]]);
}
module pwr_pusher(){
  // Tapered inner projection. Lower ramp rises at 45 degrees, so the new
  // overhang grows gradually as the front shell is printed LCD-face down.
  y_attach=W-pwr_flex_thickness+.25;
  z_face_low=pwr_z-pwr_pad_height/2;
  z_face_high=pwr_z+pwr_pad_height/2;
  // Cap remains below the tip clearance slot. Contact face is broad, flat.
  yz_prism(pwr_x-pwr_pad_width/2,pwr_pad_width,
    [[y_attach,z_face_low-(y_attach-pwr_tip_y)],[pwr_tip_y,z_face_low],
     [pwr_tip_y,z_face_high],[y_attach,pwr_top-.2]]);
}
module pwr_label(){
  // Engrave adjacent to the button with LCD face at top when reading.
  translate([pwr_label_x,W-pwr_label_depth,9]) rotate([-90,0,0])
    linear_extrude(pwr_label_depth+.1)
      text("PWR",size=pwr_label_size,font="Liberation Sans:style=Bold",
           halign="center",valign="center");
}
// The status light and the name. Seen from outside with USB-C on the left, the light is
// at the top right and the name reads down the left border.
inlay=0.6;                 // three 0.20 mm layers, as on the back
led_x=97.1; led_y=15.35;   // 7.8 from a screw post toward the other, 0.3 toward the screen
led_window=4.8;            // wider than the bore, so the black behind it holds it in
tube_in=3.8; tube_wall=1.0;
tube_top=3.2;              // the light's own top is at about 3.85
name_x=((L-65.4)/2+2.75)/2;   // the middle of the border
module name_profile(){     // the back's own lettering, same file and size
  translate([name_x,W/2]) mirror([0,1]) rotate(-90) import("UberWatch_Orbitron_engraving.svg",center=true);
}
module white(grow=0){      // grow: the pocket starts below the face, so nothing is left over it
  translate([0,0,-grow]) linear_extrude(inlay+grow) name_profile();
  translate([led_x,led_y,-grow]) cylinder(d=led_window,h=inlay+grow,$fn=96);
}
module front(){
  difference(){
    union(){ body(); translate([led_x,led_y,floor-.15]) cylinder(d=tube_in+2*tube_wall,h=tube_top-floor+.15,$fn=96); }
    white(.1);
    translate([led_x,led_y,inlay]) cylinder(d=tube_in,h=tube_top,$fn=96);   // behind the window
  }
}
module body(){
  union(){
    difference(){
      union(){
        difference(){
          rounded(L,W,frontH);
          translate([wall,wall,floor]) rounded(L-2*wall,W-2*wall,frontH,1);
          translate([(L-65.4)/2+2.75,(W-49.2)/2,-.1])cube([65.4,49.2,2]);
        }
        for(x=[bx+3.4,bx+90.2])for(y=[by+3.5,by+51.5])post(x,y,4);
      }
      // Unchanged USB-C and SD card cutouts.
      port_x(-1,by+27.9,8.5,14,8,bx+2);
      port_y(bx+57.5,-1,8.5,18,5,by+2);
      pwr_slot();
      pwr_label();
    }
    pwr_pusher();
  }
}
if(part=="white")white();else if(part=="combined"){color("#1a1a1a")front();color("white")white();}else front();
