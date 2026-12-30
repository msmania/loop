# How an entity behaves

Every tick, each entity looks around, picks the one thing it wants most, takes
one step and pays for it in energy. It has no memory and no plan: it decides
afresh every tick. Entities take their turns one after another.

The code is `live`, `decide` and `move` in [`world/step.go`](../world/step.go).
Numbers marked with a setting, such as `food.energy`, are defaults that a field
can change. The others are the same everywhere.

## The traits

These come from its genome, once, at birth: see [From genome to traits](genome.md).

| Trait | Range | Role |
| --- | --- | --- |
| size | 0.5 to 2 | body: wins fights, stores more energy |
| speed | 0.2 to 2 | body: distance per tick |
| vision | 2 to 20 | body: how far it can see |
| digestion | 0.9 to 2 | efficiency: multiplies the energy it gets from food |
| metabolism | 0.9 to 2 | efficiency: divides the energy it needs at rest |
| food pull | 0 to 1 | brain: urge to go to food when hungry |
| mate pull | 0 to 1 | brain: urge to go to a mate when ready |
| aggression | 0 to 1 | brain: urge to hunt smaller entities when hungry |
| fear | 0 to 1 | brain: urge to flee from larger entities |
| mate energy | 0.3 to 0.95 | brain: how full it must be before it mates |

## 1. Decide

Everything within its vision gives the entity an urge. Closer things pull harder.

```
closeness = 1 - distance / vision
hunger    = 1 - energy / capacity
capacity  = 100 * size              (life.capacity)
```

| Urge | Strength | Only if |
| --- | --- | --- |
| eat | food pull × hunger × closeness | |
| mate | mate pull × closeness | both are ready |
| hunt | aggression × hunger × closeness | it is more than 1.1 times the other's size |
| flee | fear × closeness | the other is more than 1.1 times its size |

The strongest single urge wins. Urges are never added up or blended: two
threats are no scarier than the closer one. With no urge, it wanders.

An entity is ready to mate when all of these are true:

- it is at least 100 ticks old (`mating.age`)
- its last mating was at least 50 ticks ago (`mating.cooldown`)
- its energy is at least mate energy × capacity

**Example.** An entity has vision 12, food pull 0.8 and fear 0.5. There is food
at distance 3 and a larger entity at distance 6.

| | Half full | 70% full |
| --- | --- | --- |
| eat | 0.8 × 0.5 × 0.75 = **0.30** | 0.8 × 0.3 × 0.75 = 0.18 |
| flee | 0.5 × 0.5 = 0.25 | 0.5 × 0.5 = **0.25** |

Half full, it risks going for the food. At 70% it runs.

## 2. Move

- **Eat, mate, hunt:** straight to the target at full speed, stopping on it.
- **Flee:** directly away at full speed.
- **Wander:** at half speed, turning a little at random.

At a wall it stops and turns towards the middle of the field.

## 3. Act

If the target is now within 0.5 + its own size:

- **Eat:** it gains 20 energy (`food.energy`) × digestion, up to its capacity.
- **Mate:** one child appears between the parents. Each parent gives it 30% of
  its energy (`mating.share`), so mating creates no energy.
- **Hunt:** they fight once. Power is size × (1 + energy / capacity), and the
  chance to win is one's share of the total power, so an attacker can lose. The
  loser loses 20 × the winner's size in energy (`fight.damage`) and dies at
  zero. An attacker that wins gains 60% of what the loser lost (`fight.gain`).

## 4. Pay

```
(0.05                             cost.base
 + 0.1   * size * size            cost.size
 + 0.005 * vision) / metabolism   cost.vision
+ 0.05  * size * distance moved²  cost.move
```

At zero energy it starves. At 2,000 ticks it dies of old age (`life.max_age`).

This is what keeps the body traits in check: being large, fast or far-sighted
helps, but costs energy every tick. Digestion and metabolism have no such
price. What keeps them low is that good genes for them are rare. The brain traits cost nothing by themselves;
they are good or bad only through what they make the entity do.
