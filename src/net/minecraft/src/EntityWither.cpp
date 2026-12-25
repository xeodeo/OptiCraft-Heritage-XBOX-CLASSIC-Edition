#include "AttributeInstance.h"
#include "EntityWither.h"
#include "AchievementList.h"
#include "Packet.h"
#include "SharedMonsterAttributes.h"

#include <cmath>
#include <vector>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "EntityAIArrowAttack.h"
#include "EntityAIHurtByTarget.h"
#include "EntityAILookIdle.h"
#include "EntityAINearestAttackableTarget.h"
#include "EntityAISwimming.h"
#include "EntityAIWander.h"
#include "EntityAIWatchClosest.h"
#include "EntityArrow.h"
#include "EntityPlayer.h"
#include "EntityWitherSkull.h"
#include "Item.h"
#include "MathHelper.h"
#include "NBTTagCompound.h"
#include "PathNavigate.h"
#include "PotionEffect.h"
#include "World.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"
#if MC_LOG_LEVEL > 0
#include "platform/PlatformCompat.h"
#endif

namespace
{
constexpr float kPi = 3.1415927f;

double randomInRange(Random &random, double min, double max)
{
	return min >= max ? min : random.nextDouble() * (max - min) + min;
}
}

bool EntityWither::attackEntitySelector(Entity *entity)
{
	EntityLivingBase *living = EntityLivingBase::asLivingBase(entity);
	return living != nullptr && living->getCreatureAttribute() != EnumCreatureAttribute::UNDEAD;
}

EntityWither::EntityWither(World *world)
	: EntityMob(world), field_82222_j(0)
{
	ensureEntityInit();
	for (int_t i = 0; i < 2; ++i)
	{
		field_82220_d[i] = field_82221_e[i] = field_82217_f[i] = field_82218_g[i] = 0.0f;
		field_82223_h[i] = field_82224_i[i] = 0;
	}
	setEntityHealth(getMaxHealth());
	texture = "/mob/wither.png";
	setSize(0.9f, 4.0f);
	immuneToFire = true;
	moveSpeed = 0.6f;
	if (getNavigator() != nullptr)
		getNavigator()->setCanSwim(true);
	tasks.addTask(0, new EntityAISwimming(this));
	tasks.addTask(2, new EntityAIArrowAttack(this, moveSpeed, 40, 20.0f));
	tasks.addTask(5, new EntityAIWander(this, moveSpeed));
	tasks.addTask(6, new EntityAIWatchClosest(this, typeid(EntityPlayer), 8.0f));
	tasks.addTask(7, new EntityAILookIdle(this));
	targetTasks.addTask(1, new EntityAIHurtByTarget(this, false));
	targetTasks.addTask(2, new EntityAINearestAttackableTarget(this, typeid(EntityLivingBase), 30.0f, 0, false, false,
		&EntityWither::attackEntitySelector));
	experienceValue = 50;
}

void EntityWither::entityInit()
{
	EntityMob::entityInit();
	dataWatcher->addObject(16, static_cast<int_t>(100));
	dataWatcher->addObject(17, static_cast<int_t>(0));
	dataWatcher->addObject(18, static_cast<int_t>(0));
	dataWatcher->addObject(19, static_cast<int_t>(0));
	dataWatcher->addObject(20, static_cast<int_t>(0));
}

void EntityWither::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityMob::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setInteger("Invul", func_82212_n());
}

void EntityWither::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityMob::readEntityFromNBT(nbttagcompound);
	func_82215_s(nbttagcompound->getInteger("Invul"));
	dataWatcher->updateObject(16, MathHelper::ceiling_float_int(getHealth()));
}

float EntityWither::getShadowSize()
{
	return height / 8.0f;
}

jstring EntityWither::getLivingSound() { return "mob.wither.idle"; }
jstring EntityWither::getHurtSound() { return "mob.wither.hurt"; }
jstring EntityWither::getDeathSound() { return "mob.wither.death"; }

const char *EntityWither::getEntityTexture()
{
	const int_t invul = func_82212_n();
	return invul > 0 && (invul > 80 || invul / 5 % 2 != 1) ? "/mob/wither_invul.png" : "/mob/wither.png";
}

void EntityWither::onLivingUpdate()
{
#if MC_LOG_LEVEL > 0
	const uint64_t witherTickStartUs = PlatformCompat::getMonotonicMicros();
#endif
	if (!worldObj->multiplayerWorld)
		dataWatcher->updateObject(16, MathHelper::ceiling_float_int(getHealth()));

	motionY *= static_cast<double>(0.6f);
	if (!worldObj->multiplayerWorld && getWatchedTargetId(0) > 0)
	{
		Entity *target = worldObj->getEntityByID(getWatchedTargetId(0));
		if (target != nullptr)
		{
			if (posY < target->posY || (!isArmored() && posY < target->posY + 5.0))
			{
				if (motionY < 0.0)
					motionY = 0.0;
				motionY += (0.5 - motionY) * static_cast<double>(0.6f);
			}

			const double dx = target->posX - posX;
			const double dz = target->posZ - posZ;
			const double distSq = dx * dx + dz * dz;
			if (distSq > 9.0)
			{
				const double dist = static_cast<double>(MathHelper::sqrt_double(distSq));
				motionX += (dx / dist * 0.5 - motionX) * static_cast<double>(0.6f);
				motionZ += (dz / dist * 0.5 - motionZ) * static_cast<double>(0.6f);
			}
		}
	}

	if (motionX * motionX + motionZ * motionZ > static_cast<double>(0.05f))
		rotationYaw = static_cast<float>(std::atan2(motionZ, motionX)) * (180.0f / kPi) - 90.0f;

	EntityMob::onLivingUpdate();

	for (int_t i = 0; i < 2; ++i)
	{
		field_82218_g[i] = field_82221_e[i];
		field_82217_f[i] = field_82220_d[i];
	}

	for (int_t i = 0; i < 2; ++i)
	{
		const int_t targetId = getWatchedTargetId(i + 1);
		Entity *target = targetId > 0 ? worldObj->getEntityByID(targetId) : nullptr;
		if (target != nullptr)
		{
			const double headX = func_82214_u(i + 1);
			const double headY = func_82208_v(i + 1);
			const double headZ = func_82213_w(i + 1);
			const double dx = target->posX - headX;
			const double dy = target->posY + static_cast<double>(target->getEyeHeight()) - headY;
			const double dz = target->posZ - headZ;
			const double horizontal = static_cast<double>(MathHelper::sqrt_double(dx * dx + dz * dz));
			const float yaw = static_cast<float>(std::atan2(dz, dx) * 180.0 / static_cast<double>(kPi)) - 90.0f;
			const float pitch = static_cast<float>(-(std::atan2(dy, horizontal) * 180.0 / static_cast<double>(kPi)));
			field_82220_d[i] = func_82204_b(field_82220_d[i], pitch, 40.0f);
			field_82221_e[i] = func_82204_b(field_82221_e[i], yaw, 10.0f);
		}
		else
		{
			field_82221_e[i] = func_82204_b(field_82221_e[i], renderYawOffset, 10.0f);
		}
	}

	const bool armored = isArmored();
#if PLATFORM_XBOX || PLATFORM_PS2
	// Console particle budget: Java 1.5.2 spawns 3-9 ambient particles every tick
	// (60-180/s) for a single Wither. Emitting them on even ticks halves particle
	// allocation/render churn while keeping a continuous smoke and armor aura.
	const bool emitAmbientParticles = (ticksExisted & 1) == 0;
#else
	const bool emitAmbientParticles = true;
#endif
	if (emitAmbientParticles)
	{
		for (int_t head = 0; head < 3; ++head)
		{
			const double hx = func_82214_u(head);
			const double hy = func_82208_v(head);
			const double hz = func_82213_w(head);
			worldObj->spawnParticle("smoke", hx + rand.nextGaussian() * static_cast<double>(0.3f),
				hy + rand.nextGaussian() * static_cast<double>(0.3f), hz + rand.nextGaussian() * static_cast<double>(0.3f),
				0.0, 0.0, 0.0);
			if (armored && worldObj->rand.nextInt(4) == 0)
			{
				worldObj->spawnParticle("mobSpell", hx + rand.nextGaussian() * static_cast<double>(0.3f),
					hy + rand.nextGaussian() * static_cast<double>(0.3f), hz + rand.nextGaussian() * static_cast<double>(0.3f),
					static_cast<double>(0.7f), static_cast<double>(0.7f), 0.5);
			}
		}

		if (func_82212_n() > 0)
		{
			for (int_t i = 0; i < 3; ++i)
			{
				worldObj->spawnParticle("mobSpell", posX + rand.nextGaussian(),
					posY + static_cast<double>(rand.nextFloat() * 3.3f), posZ + rand.nextGaussian(),
					static_cast<double>(0.7f), static_cast<double>(0.7f), static_cast<double>(0.9f));
			}
		}
	}
#if MC_LOG_LEVEL > 0
	const uint64_t witherTickUs = PlatformCompat::getMonotonicMicros() - witherTickStartUs;
	if (witherTickUs >= 2000)
	{
		MC_LOG_WARN("wither", "onLivingUpdate us=%llu invul=%d armored=%d pos=(%d,%d,%d)\n",
			static_cast<unsigned long long>(witherTickUs), func_82212_n(), armored ? 1 : 0,
			MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ));
	}
#endif
}

void EntityWither::updateAITasks()
{
#if MC_LOG_LEVEL > 0
	const uint64_t aiStartUs = PlatformCompat::getMonotonicMicros();
	int_t sideHeadQueries = 0;
#endif
	if (func_82212_n() > 0)
	{
		const int_t remaining = func_82212_n() - 1;
		if (remaining <= 0)
		{
			delete worldObj->newExplosion(this, posX, posY + static_cast<double>(getEyeHeight()), posZ, 7.0f, false);
			worldObj->playAuxSFX(1013, static_cast<int_t>(posX), static_cast<int_t>(posY), static_cast<int_t>(posZ), 0);
#if MC_LOG_LEVEL > 0
			const uint64_t spawnBlastUs = PlatformCompat::getMonotonicMicros() - aiStartUs;
			MC_LOG_WARN("wither", "spawnBlast us=%llu pos=(%d,%d,%d)\n",
				static_cast<unsigned long long>(spawnBlastUs),
				MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ));
#endif
		}
		func_82215_s(remaining);
		if (ticksExisted % 10 == 0)
			heal(10.0f);
		return;
	}

	EntityMob::updateAITasks();

	// Both side heads query the exact same 40x16x40 AABB when searching for a target;
	// share the filtered list within this tick so we never run the same chunk-entity
	// scan twice on the same tick.
	bool sideCandidatesQueried = false;
	std::vector<EntityLivingBase *> sharedSideCandidates;

	for (int_t head = 1; head < 3; ++head)
	{
		if (ticksExisted < field_82223_h[head - 1])
			continue;

		field_82223_h[head - 1] = ticksExisted + 10 + rand.nextInt(10);
		if (worldObj->difficultySetting >= 2 && field_82224_i[head - 1]++ > 15)
		{
			const float spreadXZ = 10.0f;
			const float spreadY = 5.0f;
			const double x = randomInRange(rand, posX - static_cast<double>(spreadXZ), posX + static_cast<double>(spreadXZ));
			const double y = randomInRange(rand, posY - static_cast<double>(spreadY), posY + static_cast<double>(spreadY));
			const double z = randomInRange(rand, posZ - static_cast<double>(spreadXZ), posZ + static_cast<double>(spreadXZ));
			func_82209_a(head + 1, x, y, z, true);
			field_82224_i[head - 1] = 0;
		}

		const int_t targetId = getWatchedTargetId(head);
		if (targetId > 0)
		{
			Entity *target = worldObj->getEntityByID(targetId);
			EntityLivingBase *living = EntityLivingBase::asLivingBase(target);
			if (living != nullptr && living->isEntityAlive() && !(getDistanceSqToEntity(living) > 900.0) &&
				canEntityBeSeen(living))
			{
				func_82216_a(head + 1, living);
				field_82223_h[head - 1] = ticksExisted + 40 + rand.nextInt(20);
				field_82224_i[head - 1] = 0;
			}
			else
			{
				func_82211_c(head, 0);
			}
		}
		else
		{
			if (!sideCandidatesQueried)
			{
				sideCandidatesQueried = true;
#if MC_LOG_LEVEL > 0
				++sideHeadQueries;
#endif
				const std::vector<Entity *> &rawCandidates = worldObj->getEntitiesWithinAABB(typeid(EntityLivingBase),
					boundingBox->expand(20.0, 8.0, 20.0));
				sharedSideCandidates.reserve(rawCandidates.size());
				for (Entity *candidate : rawCandidates)
				{
					if (attackEntitySelector(candidate))
						sharedSideCandidates.push_back(static_cast<EntityLivingBase *>(candidate));
				}
			}

			std::vector<EntityLivingBase *> candidates = sharedSideCandidates;
			for (int_t tries = 0; tries < 10 && !candidates.empty(); ++tries)
			{
				const int_t pick = rand.nextInt(static_cast<int_t>(candidates.size()));
				EntityLivingBase *living = candidates[static_cast<std::size_t>(pick)];
				if (living != this && living->isEntityAlive() && canEntityBeSeen(living))
				{
					EntityPlayer *player = dynamic_cast<EntityPlayer *>(living);
					if (player == nullptr || !player->capabilities.disableDamage)
						func_82211_c(head, living->entityId);
					break;
				}
				candidates.erase(candidates.begin() + pick);
			}
		}
	}

	EntityLivingBase *attackTarget = getAttackTarget();
	func_82211_c(0, attackTarget != nullptr ? attackTarget->entityId : 0);

	if (field_82222_j > 0)
	{
		--field_82222_j;
		if (field_82222_j == 0)
			destroyBlocksAround();
	}

	if (ticksExisted % 20 == 0)
		heal(1.0f);
#if MC_LOG_LEVEL > 0
	const uint64_t aiTotalUs = PlatformCompat::getMonotonicMicros() - aiStartUs;
	if (aiTotalUs >= 2000)
	{
		MC_LOG_WARN("wither", "updateAITasks us=%llu sideQueries=%d breakTimer=%d\n",
			static_cast<unsigned long long>(aiTotalUs), sideHeadQueries, field_82222_j);
	}
#endif
}

// Java World.destroyBlock(x, y, z, true) for every block of the 3x4x3 box around the Wither
// (mobGriefing is always on: this port has no game rules yet).
// Uses BulkBlockBreakScope so all 36 blocks share one column relight, one section lighting
// update and one renderer dirty mark instead of 36 separate light/dirty storms.
void EntityWither::destroyBlocksAround()
{
#if MC_LOG_LEVEL > 0
	const uint64_t destroyStartUs = PlatformCompat::getMonotonicMicros();
	const int_t lightQueueBefore = worldObj->getPendingLightingUpdateCount();
#endif
	const int_t baseY = MathHelper::floor_double(posY);
	const int_t baseX = MathHelper::floor_double(posX);
	const int_t baseZ = MathHelper::floor_double(posZ);
	std::vector<World::BulkClearedBlock> clearedBlocks;
	clearedBlocks.reserve(36);
#if PLATFORM_XBOX || PLATFORM_PS2
	struct BreakFxSample { int_t x, y, z, data; };
	BreakFxSample fxSamples[36];
	int_t fxSampleCount = 0;
#endif
	{
		World::BulkBlockBreakScope bulkScope(worldObj);
		for (int_t dx = -1; dx <= 1; ++dx)
		{
			for (int_t dz = -1; dz <= 1; ++dz)
			{
				for (int_t dy = 0; dy <= 3; ++dy)
				{
					const int_t x = baseX + dx;
					const int_t y = baseY + dy;
					const int_t z = baseZ + dz;
					const int_t id = worldObj->getBlockId(x, y, z);
					if (id <= 0 || id == Block::bedrock->blockID || id == Block::endPortal->blockID ||
						id == Block::endPortalFrame->blockID ||
						// Java 1.7.10 EntityWither.java:297: command blocks are no longer broken.
						(Block::commandBlock != nullptr && id == Block::commandBlock->blockID))
						continue;
					Block *block = Block::blocksList[id];
					if (block == nullptr)
						continue;
					const int_t meta = worldObj->getBlockMetadata(x, y, z);
#if PLATFORM_XBOX || PLATFORM_PS2
					// Java 1.5.2 plays aux 2001 per broken block; on Xbox (4x4x4 grid = 64
					// EntityDiggingFX per call) breaking 36 blocks spawns 2,304 particles
					// and 36 sounds in 1 tick. Sample up to 4 blocks evenly while breaking
					// and dropping all 36 blocks identically to Java.
					if (fxSampleCount < 36)
						fxSamples[fxSampleCount++] = {x, y, z, id + (meta << 12)};
#else
					worldObj->playAuxSFX(2001, x, y, z, id + (meta << 12));
#endif
					block->dropBlockAsItem(worldObj, x, y, z, meta, 0);
					if (worldObj->setBlock(x, y, z, 0))
						clearedBlocks.push_back({x, y, z, id});
				}
			}
		}
		bulkScope.flushLighting();
		// Java 1.5.2 setBlock(..., 0, 0, 3) passes oldBlockId to neighbor notifications.
		worldObj->notifyBulkBlockBreakNeighbors(clearedBlocks, true);
	}
#if PLATFORM_XBOX || PLATFORM_PS2
	if (fxSampleCount > 0)
	{
		const int_t maxFx = 4;
		const int_t stride = fxSampleCount > maxFx ? (fxSampleCount / maxFx) : 1;
		int_t emitted = 0;
		for (int_t i = 0; i < fxSampleCount && emitted < maxFx; i += stride, ++emitted)
			worldObj->playAuxSFX(2001, fxSamples[i].x, fxSamples[i].y, fxSamples[i].z, fxSamples[i].data);
	}
#endif
	if (!clearedBlocks.empty())
		worldObj->playAuxSFXAtEntity(nullptr, 1012, static_cast<int_t>(posX), static_cast<int_t>(posY), static_cast<int_t>(posZ), 0);
#if MC_LOG_LEVEL > 0
	if (!clearedBlocks.empty())
	{
		const uint64_t destroyUs = PlatformCompat::getMonotonicMicros() - destroyStartUs;
		MC_LOG_WARN("wither", "destroyBlocksAround us=%llu blocks=%zu lightQueue=%d->%d\n",
			static_cast<unsigned long long>(destroyUs), clearedBlocks.size(),
			lightQueueBefore, worldObj->getPendingLightingUpdateCount());
	}
#endif
}

void EntityWither::func_82206_m()
{
	func_82215_s(220);
	setEntityHealth(getMaxHealth() / 3.0f); // Java 1.6.4: float third (100 of 300)
}

void EntityWither::setInWeb()
{
}

int_t EntityWither::getTotalArmorValue() const
{
	return 4;
}

double EntityWither::func_82214_u(int_t head) const
{
	if (head <= 0)
		return posX;
	const float angle = (renderYawOffset + static_cast<float>(180 * (head - 1))) / 180.0f * kPi;
	return posX + static_cast<double>(MathHelper::cos(angle)) * 1.3;
}

double EntityWither::func_82208_v(int_t head) const
{
	return head <= 0 ? posY + 3.0 : posY + 2.2;
}

double EntityWither::func_82213_w(int_t head) const
{
	if (head <= 0)
		return posZ;
	const float angle = (renderYawOffset + static_cast<float>(180 * (head - 1))) / 180.0f * kPi;
	return posZ + static_cast<double>(MathHelper::sin(angle)) * 1.3;
}

float EntityWither::func_82204_b(float current, float target, float maxStep) const
{
	float delta = MathHelper::wrapAngleTo180_float(target - current);
	if (delta > maxStep)
		delta = maxStep;
	if (delta < -maxStep)
		delta = -maxStep;
	return current + delta;
}

void EntityWither::func_82216_a(int_t head, EntityLivingBase *target)
{
	func_82209_a(head, target->posX, target->posY + static_cast<double>(target->getEyeHeight()) * 0.5, target->posZ,
		head == 0 && rand.nextFloat() < 0.001f);
}

void EntityWither::func_82209_a(int_t head, double x, double y, double z, bool invulnerableSkull)
{
	worldObj->playAuxSFXAtEntity(nullptr, 1014, static_cast<int_t>(posX), static_cast<int_t>(posY), static_cast<int_t>(posZ), 0);
	const double headX = func_82214_u(head);
	const double headY = func_82208_v(head);
	const double headZ = func_82213_w(head);
	EntityWitherSkull *skull = new EntityWitherSkull(worldObj, this, x - headX, y - headY, z - headZ);
	if (invulnerableSkull)
		skull->setInvulnerable(true);
	skull->posY = headY;
	skull->posX = headX;
	skull->posZ = headZ;
	worldObj->spawnEntityInWorld(skull);
}

void EntityWither::attackEntityWithRangedAttack(EntityLivingBase *target, float distanceFactor)
{
	(void)distanceFactor;
	if (target != nullptr)
		func_82216_a(0, target);
}

bool EntityWither::attackEntityFrom(const DamageSource &source, float damage)
{
	if (isEntityInvulnerable())
		return false;
	if (source.getDamageType() == DamageSource::drown.getDamageType())
		return false;
	if (func_82212_n() > 0)
		return false;

	if (isArmored() && dynamic_cast<EntityArrow *>(source.getSourceOfDamage()) != nullptr)
		return false;

	Entity *attacker = source.getEntity();
	EntityLivingBase *livingAttacker = EntityLivingBase::asLivingBase(attacker);
	if (livingAttacker != nullptr && dynamic_cast<EntityPlayer *>(attacker) == nullptr &&
		livingAttacker->getCreatureAttribute() == getCreatureAttribute())
		return false;

	if (field_82222_j <= 0)
		field_82222_j = 20;
	for (int_t i = 0; i < 2; ++i)
		field_82224_i[i] += 3;
	return EntityMob::attackEntityFrom(source, damage);
}

void EntityWither::dropFewItems(bool recentlyHitByPlayer, int_t lootingLevel)
{
	(void)recentlyHitByPlayer;
	(void)lootingLevel;
	if (Item::netherStar != nullptr)
		dropItem(Item::netherStar->shiftedIndex, 1);
	// Java 1.7.10 EntityWither.dropFewItems: everyone within 50/100/50 blocks gets killWither.
	if (boundingBox != nullptr)
		AchievementList::triggerForPlayersIn(worldObj, boundingBox->minX - 50.0, boundingBox->minY - 100.0, boundingBox->minZ - 50.0,
		                                     boundingBox->maxX + 50.0, boundingBox->maxY + 100.0, boundingBox->maxZ + 50.0,
		                                     AchievementList::killWither);
}

void EntityWither::despawnEntity()
{
	entityAge = 0;
}

int_t EntityWither::getBrightnessForRender(float partialTick)
{
	(void)partialTick;
	return 15728880;
}

bool EntityWither::canBeCollidedWith()
{
	return !isDead;
}

int_t EntityWither::getBossHealth() const
{
	return dataWatcher->getWatchableObjectInt(16);
}

void EntityWither::fall(float distance)
{
	(void)distance;
}

void EntityWither::addPotionEffect(PotionEffect *effect)
{
	// Immune to potion effects; the caller hands over ownership.
	delete effect;
}

bool EntityWither::isAIEnabled()
{
	return true;
}

void EntityWither::applyEntityAttributes()
{
	EntityMob::applyEntityAttributes();
	getEntityAttribute(SharedMonsterAttributes::maxHealth)->setAttribute(300.0);
	getEntityAttribute(SharedMonsterAttributes::movementSpeed)->setAttribute(0.6000000238418579);
	getEntityAttribute(SharedMonsterAttributes::followRange)->setAttribute(40.0);
}

float EntityWither::func_82207_a(int_t head) const
{
	return field_82221_e[head];
}

float EntityWither::func_82210_r(int_t head) const
{
	return field_82220_d[head];
}

int_t EntityWither::func_82212_n() const
{
	return dataWatcher->getWatchableObjectInt(20);
}

void EntityWither::func_82215_s(int_t ticks)
{
	dataWatcher->updateObject(20, ticks);
}

int_t EntityWither::getWatchedTargetId(int_t head) const
{
	return dataWatcher->getWatchableObjectInt(17 + head);
}

void EntityWither::func_82211_c(int_t head, int_t entityId)
{
	dataWatcher->updateObject(17 + head, entityId);
}

bool EntityWither::isArmored() const
{
	// Java 1.6.4 EntityWither.isArmored: float health <= max / 2. A protocol-61 server (1.5.2 or a translator)
	// still only sends the 1.5.2 int health in watcher slot 16, so read that there (same rule as BossStatus).
	const bool proto61Server = worldObj != nullptr && worldObj->multiplayerWorld && !Packet::isWire78();
	const float health = proto61Server ? static_cast<float>(getBossHealth()) : getHealth();
	return health <= getMaxHealth() / 2.0f;
}

EnumCreatureAttribute EntityWither::getCreatureAttribute() const
{
	return EnumCreatureAttribute::UNDEAD;
}

void EntityWither::mountEntity(Entity *entity)
{
	(void)entity;
	ridingEntity = nullptr;
}
