#pragma once

// net.minecraft.src.Direction
class Direction
{
public:
	static const int offsetX[4];
	static const int offsetZ[4];
	static const int headInvisibleFace[4];
	static const int vineGrowth[6];
	static const int footInvisibleFaceRemap[4];
	static const int enderEyeMetaToDirection[4];
	static const int field_35868_g[4];
	static const int bedDirection[4][6];

	static const int rotateOpposite[4];
	// Java 1.5.2 Direction.rotateRight / rotateLeft / getMovementDirection:
	// used by Entity::setInPortal and Teleporter to rotate entity velocity and
	// yaw from the entry portal orientation to the destination portal.
	static const int rotateRight[4];
	static const int rotateLeft[4];
	static const int facingToDirection[6];
	static const int directionToFacing[4];

	static int getMovementDirection(double dx, double dz);
};
