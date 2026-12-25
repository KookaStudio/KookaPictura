use crate::digimarc::{Durability, WatermarkKind, MAX_CREATOR_ID, MAX_ID};

use super::*;

pub(crate) fn build_embed_watermark(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::EmbedWatermark {
            kind: pick(
                &[WatermarkKind::ImageId, WatermarkKind::TransactionId],
                ctx,
                "watermark_type",
                0,
            ),
            creator_id: ctx.u32v("creator_id").min(MAX_CREATOR_ID),
            id: ctx.u32v("image_id").min(MAX_ID),
            durability: pick(&Durability::ALL, ctx, "watermark_durability", 1),
        }
    })
}
