use super::*;

pub(crate) fn build_ntsc_colors(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::NtscColors
    })
}

pub(crate) fn build_de_interlace(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::DeInterlace {
            field: pick(&INTERLACE_FIELDS, ctx, "eliminate", 0),
            method: pick(&DEINTERLACE_METHODS, ctx, "create_new_fields_by", 0),
        }
    })
}
