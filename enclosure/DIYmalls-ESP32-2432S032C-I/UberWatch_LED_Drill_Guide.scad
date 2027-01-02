// Drill guide for the status light, for UberWatch fronts printed without a window.
// Same coordinates as UberWatch_RC4_Front.scad, whose face (z=0) sits on this plate.
// The tab fits the screen opening and the two walls the outside corner, so it only
// seats at the end away from USB-C. Print it as it lies, no supports. Units: mm.
L=108.1; W=63.1;                 // the front
win_x=89.5; win_y=6.95;          // the screen opening's edges beside the light
led_x=97.1; led_y=15.35;         // the light: 7.8 from a screw post toward the other, 0.3 toward the screen
bit=3.0;                         // the drill
play=0.25;                       // round the outside of the case
plate=6; wall=2.4; high=8;
x0=78; y1=38;
difference(){
  union(){
    translate([x0,-play-wall,-plate]) cube([L+play+wall-x0,y1+play+wall,plate]);
    translate([L+play,-play-wall,-.1]) cube([wall,y1+play+wall,high+.1]);
    translate([x0,-play-wall,-.1]) cube([L+play+wall-x0,wall,high+.1]);
    translate([x0+2,win_y+4,-.1]) cube([win_x-.5-x0-2,y1-win_y-8,1.3]);
  }
  translate([led_x,led_y,-plate-.1]) cylinder(d=bit+.25,h=plate+.2,$fn=64);
  translate([led_x,led_y,-plate-.01]) cylinder(d1=bit+2,d2=bit+.25,h=.9,$fn=64);
  // Read from the drilling side.
  translate([led_x-7,led_y+14,-plate-.05]) mirror([1,0,0]) linear_extrude(.65) text(str(bit," mm"),size=4,font="Liberation Sans:style=Bold",halign="center",valign="center");
  translate([(x0+L+play+wall)/2,3.6,-plate-.05]) mirror([1,0,0]) linear_extrude(.65) text("SD CARD SIDE",size=2.7,font="Liberation Sans:style=Bold",halign="center",valign="center");
}
