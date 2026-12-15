// SPDX-License-Identifier: GPL-2.0
/*
 * BPF_MAP_TYPE_DEVMAP_HASH: network devices, looked up with any u32 key.
 *
 * Android's tethering keeps its interfaces in such a map (tether_dev_map).
 * An entry holds a reference to its device and goes away with it, as in
 * newer kernels.  There is no XDP redirect into the map, XDP programs can
 * not be loaded on this kernel.
 */
#include <linux/bpf.h>
#include <linux/filter.h>
#include <linux/log2.h>
#include <linux/netdevice.h>
#include <linux/nsproxy.h>
#include <linux/rculist.h>
#include <linux/slab.h>
#include <linux/spinlock.h>

#define DEV_CREATE_FLAG_MASK \
	(BPF_F_NUMA_NODE | BPF_F_RDONLY | BPF_F_WRONLY)

struct dev_map_entry {
	struct hlist_node node;
	struct net_device *dev;
	struct rcu_head rcu;
	u32 key;
	/* what a lookup returns */
	u32 ifindex;
};

struct dev_map {
	struct bpf_map map;
	struct list_head list;
	struct hlist_head *buckets;
	u32 n_buckets;
	/* protects the buckets and items */
	spinlock_t lock;
	u32 items;
};

/* all maps, so that a device which goes away can be dropped from them */
static DEFINE_SPINLOCK(dev_map_list_lock);
static LIST_HEAD(dev_map_list);

static struct dev_map *to_dev_map(struct bpf_map *map)
{
	return container_of(map, struct dev_map, map);
}

static struct hlist_head *dev_map_bucket(struct dev_map *dmap, u32 key)
{
	return &dmap->buckets[key & (dmap->n_buckets - 1)];
}

static struct bpf_map *dev_map_alloc(union bpf_attr *attr)
{
	struct dev_map *dmap;
	int err;
	u32 i;

	if (!capable(CAP_NET_ADMIN))
		return ERR_PTR(-EPERM);

	/* the 8 byte value with an XDP program in it is not supported */
	if (attr->max_entries == 0 || attr->max_entries > 1U << 31 ||
	    attr->key_size != sizeof(u32) || attr->value_size != sizeof(u32) ||
	    attr->map_flags & ~DEV_CREATE_FLAG_MASK)
		return ERR_PTR(-EINVAL);

	/* a lookup returns a pointer into the entry, programs must not write */
	attr->map_flags |= BPF_F_RDONLY_PROG;

	dmap = kzalloc(sizeof(*dmap), GFP_USER);
	if (!dmap)
		return ERR_PTR(-ENOMEM);

	bpf_map_init_from_attr(&dmap->map, attr);
	spin_lock_init(&dmap->lock);
	dmap->n_buckets = roundup_pow_of_two(dmap->map.max_entries);

	err = bpf_map_charge_init(&dmap->map.memory,
				  (u64)dmap->n_buckets * sizeof(*dmap->buckets));
	if (err)
		goto free_map;

	dmap->buckets = bpf_map_area_alloc((u64)dmap->n_buckets *
					   sizeof(*dmap->buckets),
					   dmap->map.numa_node);
	if (!dmap->buckets) {
		err = -ENOMEM;
		goto free_charge;
	}
	for (i = 0; i < dmap->n_buckets; i++)
		INIT_HLIST_HEAD(&dmap->buckets[i]);

	spin_lock(&dev_map_list_lock);
	list_add_tail_rcu(&dmap->list, &dev_map_list);
	spin_unlock(&dev_map_list_lock);

	return &dmap->map;

free_charge:
	bpf_map_charge_finish(&dmap->map.memory);
free_map:
	kfree(dmap);
	return ERR_PTR(err);
}

static void dev_map_free_entry(struct rcu_head *rcu)
{
	struct dev_map_entry *entry;

	entry = container_of(rcu, struct dev_map_entry, rcu);
	dev_put(entry->dev);
	kfree(entry);
}

/* called with dmap->lock held */
static void dev_map_remove(struct dev_map *dmap, struct dev_map_entry *entry)
{
	hlist_del_rcu(&entry->node);
	dmap->items--;
	call_rcu(&entry->rcu, dev_map_free_entry);
}

static void dev_map_free(struct bpf_map *map)
{
	struct dev_map *dmap = to_dev_map(map);
	struct dev_map_entry *entry;
	struct hlist_node *next;
	u32 i;

	spin_lock(&dev_map_list_lock);
	list_del_rcu(&dmap->list);
	spin_unlock(&dev_map_list_lock);

	/* programs and the notifier may still look at the map */
	synchronize_rcu();

	spin_lock_bh(&dmap->lock);
	for (i = 0; i < dmap->n_buckets; i++)
		hlist_for_each_entry_safe(entry, next, &dmap->buckets[i], node)
			dev_map_remove(dmap, entry);
	spin_unlock_bh(&dmap->lock);

	/* the entries do not point to the map, they can outlive it */
	bpf_map_area_free(dmap->buckets);
	kfree(dmap);
}

static struct dev_map_entry *dev_map_find(struct dev_map *dmap, u32 key)
{
	struct dev_map_entry *entry;

	hlist_for_each_entry_rcu(entry, dev_map_bucket(dmap, key), node)
		if (entry->key == key)
			return entry;

	return NULL;
}

static void *dev_map_lookup_elem(struct bpf_map *map, void *key)
{
	struct dev_map_entry *entry = dev_map_find(to_dev_map(map), *(u32 *)key);

	return entry ? &entry->ifindex : NULL;
}

static int dev_map_get_next_key(struct bpf_map *map, void *key, void *next_key)
{
	struct dev_map *dmap = to_dev_map(map);
	struct dev_map_entry *entry;
	struct hlist_node *node;
	u32 i = 0;

	entry = key ? dev_map_find(dmap, *(u32 *)key) : NULL;
	if (entry) {
		node = rcu_dereference_raw(hlist_next_rcu(&entry->node));
		if (node)
			goto found;
		i = (entry->key & (dmap->n_buckets - 1)) + 1;
	}

	for (; i < dmap->n_buckets; i++) {
		node = rcu_dereference_raw(hlist_first_rcu(&dmap->buckets[i]));
		if (node)
			goto found;
	}

	return -ENOENT;

found:
	*(u32 *)next_key = hlist_entry(node, struct dev_map_entry, node)->key;
	return 0;
}

static int dev_map_update_elem(struct bpf_map *map, void *key, void *value,
			       u64 flags)
{
	struct dev_map *dmap = to_dev_map(map);
	struct dev_map_entry *old, *new;
	u32 ifindex = *(u32 *)value;
	int err;

	if (flags > BPF_EXIST || !ifindex)
		return -EINVAL;

	new = kzalloc(sizeof(*new), GFP_ATOMIC | __GFP_NOWARN);
	if (!new)
		return -ENOMEM;

	new->key = *(u32 *)key;
	new->ifindex = ifindex;

	spin_lock_bh(&dmap->lock);
	/*
	 * Under the lock: a device that unregisters is removed from the maps
	 * after it can no longer be found, so it can not be added behind the
	 * back of the notifier.
	 */
	new->dev = dev_get_by_index_rcu(current->nsproxy->net_ns, ifindex);
	if (!new->dev) {
		err = -EINVAL;
		goto out_free;
	}

	old = dev_map_find(dmap, new->key);
	if (old && flags == BPF_NOEXIST) {
		err = -EEXIST;
		goto out_free;
	}
	if (!old && flags == BPF_EXIST) {
		err = -ENOENT;
		goto out_free;
	}
	if (!old && dmap->items >= dmap->map.max_entries) {
		err = -E2BIG;
		goto out_free;
	}

	dev_hold(new->dev);
	if (old)
		dev_map_remove(dmap, old);
	hlist_add_head_rcu(&new->node, dev_map_bucket(dmap, new->key));
	dmap->items++;
	spin_unlock_bh(&dmap->lock);

	return 0;

out_free:
	spin_unlock_bh(&dmap->lock);
	kfree(new);
	return err;
}

static int dev_map_delete_elem(struct bpf_map *map, void *key)
{
	struct dev_map *dmap = to_dev_map(map);
	struct dev_map_entry *entry;

	spin_lock_bh(&dmap->lock);
	entry = dev_map_find(dmap, *(u32 *)key);
	if (entry)
		dev_map_remove(dmap, entry);
	spin_unlock_bh(&dmap->lock);

	return entry ? 0 : -ENOENT;
}

const struct bpf_map_ops dev_map_hash_ops = {
	.map_meta_equal = bpf_map_meta_equal,
	.map_alloc = dev_map_alloc,
	.map_free = dev_map_free,
	.map_get_next_key = dev_map_get_next_key,
	.map_lookup_elem = dev_map_lookup_elem,
	.map_update_elem = dev_map_update_elem,
	.map_delete_elem = dev_map_delete_elem,
	.map_check_btf = map_check_no_btf,
};

static void dev_map_drop_device(struct dev_map *dmap, struct net_device *dev)
{
	struct dev_map_entry *entry;
	struct hlist_node *next;
	u32 i;

	spin_lock_bh(&dmap->lock);
	for (i = 0; i < dmap->n_buckets; i++)
		hlist_for_each_entry_safe(entry, next, &dmap->buckets[i], node)
			if (entry->dev == dev)
				dev_map_remove(dmap, entry);
	spin_unlock_bh(&dmap->lock);
}

static int dev_map_notification(struct notifier_block *nb, unsigned long event,
				void *ptr)
{
	struct net_device *dev = netdev_notifier_info_to_dev(ptr);
	struct dev_map *dmap;

	/* sent again until the last reference is gone */
	if (event == NETDEV_UNREGISTER) {
		rcu_read_lock();
		list_for_each_entry_rcu(dmap, &dev_map_list, list)
			dev_map_drop_device(dmap, dev);
		rcu_read_unlock();
	}

	return NOTIFY_OK;
}

static struct notifier_block dev_map_notifier = {
	.notifier_call = dev_map_notification,
};

static int __init dev_map_init(void)
{
	return register_netdevice_notifier(&dev_map_notifier);
}
subsys_initcall(dev_map_init);
