#ifndef UNIT_TRANSFER
#define UNIT_TRANSFER 
#include <iostream>
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
//1.rad/s to °/s
//convert rad/s to °/s
double rads_to_deg_s(double rads);


//convert °/s to rad/s 
double deg_s_to_rads(double deg_s);


//convert radians to degrees
double rad_to_deg(double rad);


//convert degrees to radians
double deg_to_rad(double deg);


//rpm to rad/s
double rpm_to_rads(double rpm);


//rad/s to rpm
double rads_to_rpm(double rads); 


//convert rpm to °/s
double rpm_to_degs(double rpm);


//convert °/s to rpm
double degs_to_rpm(double degs);


#endif