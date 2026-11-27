# Four-wheel steering and drive rover kinematics

This guide describes the **ideal, level-ground, no-slip** motion of a rover with four independently driven wheels and four independently steered wheels. It is a calculation guide, not a change to the ENCOS controller.

## 1. Geometry and coordinates

Use the centers of the tire contact patches, not the edges of the chassis, to define the kinematic rectangle.

| Measurement | Symbol | Value |
| --- | ---: | ---: |
| Wheelbase, front-to-rear wheel-center distance | $L$ | $1.825\ \mathrm{m}$ |
| Front and rear track, left-to-right wheel-center distance | $W$ | $1.305\ \mathrm{m}$ |
| Wheel diameter | $d$ | $0.400\ \mathrm{m}$ |
| Effective wheel radius (half the diameter) | $r$ | $0.200\ \mathrm{m}$ |
| Chassis width | $B$ | $1.000\ \mathrm{m}$ |
| Chassis length | $D$ | $1.560\ \mathrm{m}$ |

The stated wheelbase is longer than the stated chassis length because the wheels extend beyond the chassis. Use $L$ and $W$ between the **steering-axis or contact-patch centers** for control. $B$ and $D$ matter for clearance and collision planning; they do not replace $L$ and $W$ in the wheel-speed equations. Tire width, steering-axis offset, and suspension motion can change the effective contact positions.

Put the body origin midway between the four wheel centers. Let $x$ point forward, $y$ point left, and positive yaw rate $\omega$ turn the rover counterclockwise when viewed from above. Then:

| Wheel | Drive CAN | Steering CAN | $x_i$ (m) | $y_i$ (m) |
| --- | ---: | ---: | ---: | ---: |
| Front left (FL, 左前) | 7 | 8 | $+0.9125$ | $+0.6525$ |
| Front right (FR, 右前) | 1 | 2 | $+0.9125$ | $-0.6525$ |
| Rear left (RL, 左后) | 5 | 6 | $-0.9125$ | $+0.6525$ |
| Rear right (RR, 右后) | 3 | 4 | $-0.9125$ | $-0.6525$ |

Here **drive** means the odd-ID velocity command. **Steering** means the even-ID position command. A steering motor's `POS speed` is its allowed steering motion speed, not the desired rolling speed of that wheel.

## 2. Inverse kinematics: body motion to wheel commands

Choose body-frame forward velocity $v_x$ in m/s, leftward velocity $v_y$ in m/s, and yaw rate $\omega$ in rad/s. At wheel $i$, the required ground-velocity vector is

$$
\begin{aligned}
v_{x,i} &= v_x-\omega y_i,\\
v_{y,i} &= v_y+\omega x_i.
\end{aligned}
$$

### 2.1 Derivation from rigid-body motion

The body twist is

$$
\mathbf t=\begin{bmatrix}v_x\\v_y\\\omega\end{bmatrix}.
$$

The position of wheel $i$ in body coordinates is

$$
\mathbf p_i=\begin{bmatrix}x_i\\y_i\end{bmatrix}.
$$

For planar motion, the angular velocity vector is $\boldsymbol\omega=[0,0,\omega]^T$. The velocity of a point on a rigid body is the body-origin velocity plus the cross product $\boldsymbol\omega\times\mathbf p_i$:

$$
\begin{aligned}
\mathbf v_i
&=\begin{bmatrix}v_x\\v_y\\0\end{bmatrix}
 +\begin{bmatrix}0\\0\\\omega\end{bmatrix}
 \times\begin{bmatrix}x_i\\y_i\\0\end{bmatrix}\\
&=\begin{bmatrix}v_x-\omega y_i\\v_y+\omega x_i\\0\end{bmatrix}.
\end{aligned}
$$

This explains the signs: during a positive counterclockwise turn, a point on the left ($y_i>0$) loses forward velocity, while a point on the right ($y_i<0$) gains forward velocity. A point in front ($x_i>0$) gains leftward velocity, while a point behind loses it.

For this rover, define

$$
a=\frac{L}{2}=0.9125\ \mathrm m,\qquad b=\frac{W}{2}=0.6525\ \mathrm m.
$$

The four velocity vectors are therefore

$$
\begin{array}{c|cc}
\text{wheel} & v_{x,i} & v_{y,i}\\ \hline
FL & v_x-b\omega & v_y+a\omega\\
FR & v_x+b\omega & v_y+a\omega\\
RL & v_x-b\omega & v_y-a\omega\\
RR & v_x+b\omega & v_y-a\omega
\end{array}
$$

This table is the complete inverse-kinematics calculation before steering and drive sign conventions are applied.

### 2.2 No-slip wheel constraint

The unit vector along wheel $i$ is

$$
\mathbf s_i=\begin{bmatrix}\cos\delta_i\\\sin\delta_i\end{bmatrix}.
$$

The unit vector perpendicular to the wheel plane is

$$
\mathbf n_i=\begin{bmatrix}-\sin\delta_i\\\cos\delta_i\end{bmatrix}.
$$

An ideal wheel can generate rolling velocity along $\mathbf s_i$, but it cannot generate lateral velocity along $\mathbf n_i$. Therefore the no-slip condition is

$$
\mathbf n_i^T\mathbf v_i=0.
$$

Substituting the rigid-body velocity gives

$$
-\sin\delta_i(v_x-\omega y_i)
 +\cos\delta_i(v_y+\omega x_i)=0.
$$

The rolling speed is the projection onto the wheel axis:

$$
u_i=\mathbf s_i^T\mathbf v_i
 =\cos\delta_i(v_x-\omega y_i)
 +\sin\delta_i(v_y+\omega x_i).
$$

When $\delta_i$ is selected from `atan2`, the no-slip equation is satisfied automatically and this projection equals the vector magnitude shown above.

### 2.3 Matrix form of inverse kinematics

Before choosing the steering angles, each wheel's Cartesian velocity is a linear function of the body twist:

$$
\begin{bmatrix}v_{x,i}\\v_{y,i}\end{bmatrix}
=\underbrace{\begin{bmatrix}1&0&-y_i\\0&1&x_i\end{bmatrix}}_{J_i}
\begin{bmatrix}v_x\\v_y\\\omega\end{bmatrix}.
$$

For all four wheels, stack the rows into an $8\times3$ matrix:

$$
\begin{bmatrix}
v_{x,FL}\\v_{y,FL}\\v_{x,FR}\\v_{y,FR}\\v_{x,RL}\\v_{y,RL}\\v_{x,RR}\\v_{y,RR}
\end{bmatrix}
=\begin{bmatrix}
1&0&-b\\0&1&a\\
1&0&+b\\0&1&a\\
1&0&-b\\0&1&-a\\
1&0&+b\\0&1&-a
\end{bmatrix}
\begin{bmatrix}v_x\\v_y\\\omega\end{bmatrix}.
$$

The matrix is useful in software because the geometry is stored once and every commanded body twist uses the same multiplication. It also makes units explicit: the first two columns multiply m/s values, and the last column multiplies rad/s by metre to produce m/s.

If the wheel can steer freely, point it along that vector and roll at its magnitude:

$$
\delta_i=\operatorname{atan2}(v_{y,i},v_{x,i}),\qquad
u_i=\sqrt{v_{x,i}^{2}+v_{y,i}^{2}}.
$$

$\delta_i$ is the desired **physical wheel heading**, measured counterclockwise from forward. Convert radians to degrees with $180/\pi$ before filling a steering position command if its protocol uses degrees. $u_i$ is wheel contact speed in m/s. When both vector components are zero, hold the previous steering angle and set rolling speed to zero; `atan2(0,0)` does not specify a useful heading.

If steering travel is limited, an equivalent command is $\delta_i\pm180^\circ$ with **negative** rolling speed $-u_i$. Choose the pair that fits the actual steering limits and moves the steering motor the shorter safe distance. Apply calibrated steering zero and sign offsets after this geometric calculation:

$$
\text{steering CAN position}_i
=\text{offset}_i+\text{steering sign}_i\,\delta_i.
$$

The offsets and signs must be measured on the real rover; the geometry alone cannot determine them.

### Convert wheel speed to drive-motor RPM

For your 40 cm wheels, use an initial effective rolling radius of $r=0.200\ \mathrm{m}$. The actual loaded rolling radius can be slightly smaller, so measure it under rover weight when tuning. If the drive gear ratio is $G_i$ **motor revolutions per wheel revolution**, then

$$
n_{\mathrm{wheel},i}=\frac{60u_i}{2\pi r_i},\qquad
n_{\mathrm{motor},i}=\sigma_i G_i n_{\mathrm{wheel},i}.
$$

With $r=0.200\ \mathrm{m}$ and no gearbox ($G_i=1$),

$$
n_{\mathrm{wheel},i}=\frac{60}{2\pi(0.200)}u_i
\approx47.746\,u_i\ \mathrm{RPM}.
$$

For a geared motor, multiply that result by $G_i$. For example, the worked-example FL speed $u_{FL}=0.4121\ \mathrm{m/s}$ is about $19.68\ \mathrm{wheel\ RPM}$, so CAN 7 receives approximately $+19.68G_{FL}$ RPM under the stated left-wheel sign convention.

For the angle-flipped choice above, use negative $u_i$ in these equations. In the convention you described for straight forward driving, $\sigma_i=+1$ for CAN **7 and 5** (left drive wheels), and $\sigma_i=-1$ for CAN **1 and 3** (right drive wheels). Thus straight forward motion uses positive left motor RPM and negative right motor RPM. Keep the transmitted signed RPM: it identifies motor rotation. Check all four signs at low speed with wheels off the ground before commanding ground motion.

You still need each wheel's measured loaded radius and drive gear ratio for an accurate motor-RPM command. The chassis width and length cannot supply them. If the motor controller already reports **wheel RPM** rather than rotor RPM, use $G_i=1$.

## 3. Common motions

| Motion | Body command | Steering and rolling result |
| --- | --- | --- |
| Straight forward/backward | $v_y=0,\ \omega=0$ | All wheel axes align forward; all physical wheel speeds equal $v_x$ (signed). Right motor command signs are opposite to left. |
| Crab sideways | $v_x=0,\ \omega=0$ | All wheel axes point $+90^\circ$ or $-90^\circ$; equal physical wheel speeds. Requires sufficient steering travel. |
| Diagonal crab | $\omega=0$ | All wheels have heading $\operatorname{atan2}(v_y,v_x)$ and speed $\sqrt{v_x^2+v_y^2}$. |
| Curved path | $\omega\ne0$ | Each wheel has its own heading and speed from Section 2. |
| Spin about center | $v_x=v_y=0,\ \omega\ne0$ | Each wheel rolls tangent to a circle around the body origin. |

For a **left turn** with $v_x>0$, $v_y=0$, and turn radius $R=v_x/\omega>W/2$, the four steering headings are

$$
\begin{array}{ll}
\delta_{FL}=+\tan^{-1}\!\left(\dfrac{L/2}{R-W/2}\right), &
\delta_{FR}=+\tan^{-1}\!\left(\dfrac{L/2}{R+W/2}\right),\\[8pt]
\delta_{RL}=-\delta_{FL}, & \delta_{RR}=-\delta_{FR}.
\end{array}
$$

These are four-wheel-steering angles. The inside wheels have the larger absolute steering angle. Their rolling speeds are also different; calculate them with Section 2. For a right turn, use negative $\omega$ in the general equations.

For a center spin, every wheel has the same speed magnitude

$$
|u_i|=|\omega|\sqrt{(L/2)^2+(W/2)^2}
=1.12179|\omega|\ \mathrm{m/s}.
$$

The wheel headings are tangent to the circle. For a counterclockwise spin, one equivalent set with steering angles within about $\pm54.43^\circ$ is:

| Wheel | Steering heading | Signed physical rolling speed |
| --- | ---: | ---: |
| FL | $-54.43^\circ$ | negative |
| FR | $+54.43^\circ$ | positive |
| RL | $+54.43^\circ$ | negative |
| RR | $-54.43^\circ$ | positive |

This uses the $180^\circ$ heading flip for FL and RL. Reverse the signed speeds for a clockwise spin, or recompute all headings from Section 2. Confirm that the actual steering linkage can reach these angles.

## 4. Worked curved-path example

Suppose the desired body command is $v_x=0.5\ \mathrm{m/s}$, $v_y=0$, and $\omega=+0.2\ \mathrm{rad/s}$. The center follows a circle of radius $R=v_x/\omega=2.5\ \mathrm{m}$ to the left.

| Wheel | $v_{x,i}$ (m/s) | $v_{y,i}$ (m/s) | $\delta_i$ | $u_i$ (m/s) |
| --- | ---: | ---: | ---: | ---: |
| FL | 0.3695 | +0.1825 | +26.285° | 0.4121 |
| FR | 0.6305 | +0.1825 | +16.143° | 0.6564 |
| RL | 0.3695 | -0.1825 | -26.285° | 0.4121 |
| RR | 0.6305 | -0.1825 | -16.143° | 0.6564 |

Using your nominal $r=0.200\ \mathrm{m}$ and $G_{FL}=1$, the FL wheel's magnitude is $60(0.4121)/(2\pi\,0.200)\approx19.68\ \mathrm{rpm}$; CAN 7 would receive $+19.68\ \mathrm{rpm}$. If the FL drive ratio is, for example, $G_{FL}=6$, the motor command becomes approximately $+118.1\ \mathrm{rpm}$. Replace that example ratio with the measured ratio for your drive train.

## 5. Forward kinematics: wheel feedback to estimated body motion

Forward kinematics reverses the process: measured steering angles and signed wheel speeds are used to estimate the body twist $(v_x,v_y,\omega)$. With four steerable wheels there are more measurements than the three unknown body velocities, so use all wheels and solve a least-squares problem.

Let $q_i$ be **signed physical contact speed** in m/s from the measured drive RPM, and let $\delta_i$ be the measured physical wheel heading. Undo the drive-motor sign and gearing first:

$$
q_i=\frac{2\pi r_i}{60G_i}\,\sigma_i n_{\mathrm{motor},i}.
$$

With little lateral slip, each wheel contributes one equation:

$$
q_i=(\cos\delta_i)v_x+(\sin\delta_i)v_y
+(-y_i\cos\delta_i+x_i\sin\delta_i)\omega.
$$

This equation is obtained by projecting the rigid-body velocity onto the measured wheel axis. Define one row per wheel:

$$
\mathbf a_i=\begin{bmatrix}
\cos\delta_i & \sin\delta_i & -y_i\cos\delta_i+x_i\sin\delta_i
\end{bmatrix}.
$$

Then $q_i=\mathbf a_i\mathbf t$. Stacking all four wheels gives

$$
A=\begin{bmatrix}\mathbf a_{FL}\\\mathbf a_{FR}\\\mathbf a_{RL}\\\mathbf a_{RR}\end{bmatrix},
\qquad
\mathbf q=\begin{bmatrix}q_{FL}\\q_{FR}\\q_{RL}\\q_{RR}\end{bmatrix},
\qquad
A\mathbf t\approx\mathbf q.
$$

The ordinary least-squares estimate minimizes the squared rolling-speed error:

$$
\hat{\mathbf t}=\underset{\mathbf t}{\operatorname{argmin}}\;\|A\mathbf t-\mathbf q\|_2^2.
$$

If $A^TA$ is well-conditioned, the normal-equation expression is

$$
\hat{\mathbf t}=(A^TA)^{-1}A^T\mathbf q.
$$

In real software, use a QR or SVD pseudoinverse instead of explicitly calculating $(A^TA)^{-1}$; it is numerically safer when the steering geometry is close to singular. With measurement weights $w_i$ (for example, lower weight for a slipping wheel), use

$$
\hat{\mathbf t}=(A^TWA)^{-1}A^TW\mathbf q,
\qquad W=\operatorname{diag}(w_{FL},w_{FR},w_{RL},w_{RR}).
$$

After estimating the twist, predict each wheel's Cartesian velocity:

$$
\hat{\mathbf v}_i=\begin{bmatrix}\hat v_x-\hat\omega y_i\\\hat v_y+\hat\omega x_i\end{bmatrix}.
$$

The predicted lateral velocity is a useful slip diagnostic:

$$
e_{\perp,i}=\mathbf n_i^T\hat{\mathbf v}_i
=-\sin\delta_i(\hat v_x-\hat\omega y_i)
 +\cos\delta_i(\hat v_y+\hat\omega x_i).
$$

The predicted rolling speed is $\hat u_i=\mathbf s_i^T\hat{\mathbf v}_i$. Compare $\hat u_i$ with measured $q_i$. A large rolling residual $q_i-\hat u_i$ can indicate a bad wheel-speed scale, wrong motor sign, or drive slip. A large lateral residual $e_{\perp,i}$ can indicate a wrong steering zero/sign, steering lag, or lateral tire slip.

Forward kinematics can become poorly constrained for some steering configurations, so combine it with an IMU or other localization when reliable yaw is needed.

## 6. Practical command sequence and limits

1. Measure effective tire radius under load, motor-to-wheel gear ratio, steering zero, steering sign, and safe steering travel for each wheel.
2. Choose a desired $(v_x,v_y,\omega)$ and compute the four wheel headings and signed physical rolling speeds.
3. Apply steering offsets and drive signs; convert wheel speeds to signed motor RPM.
4. Limit steering angle, steering slew rate, motor RPM, acceleration, and current. If a wheel command exceeds a limit, scale the **whole body command** and calculate again so the wheels remain coordinated.
5. Command steering toward its target; wait until measured angles are close enough before applying substantial drive speed. Ramp drive speeds smoothly.
6. Use feedback to verify wheel speeds and steering angles. On timeout or communication loss, command a safe stop according to the rover's hardware and operating procedure.

The ENCOS **POS current** and **Speed current** fields are current thresholds in amperes. They are not calculated by these velocity-level kinematic equations. The **POS speed** field limits how quickly a steering motor can reach its target angle; it does not set the rover's forward speed. Tire force, torque, traction, and current limits require a separate dynamics model and measurements.
