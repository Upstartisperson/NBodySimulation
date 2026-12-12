% Gravity-only GPU benchmark. Run this script with gravity_frames.csv beside it.
% Each sample advances the simulation by one fixed step. GPU timestamp
% intervals include dispatches, memory barriers, and any GPU queue gaps.
% Wall time includes CPU submission and waiting for simulation completion.
% Warm-up, shader compilation, readback, rendering, and swaps are excluded.
%
% Intel Iris Xe, OpenGL 4.6.0 build 32.0.101.7088, MSVC x64 /O2.
% 15 galaxies, seed 42, theta 5, G = 1, squared softening = 0.01, dt = 10.
% Barnes-Hut compacts coincident Morton codes as part of its normal step.
% All pairs preserves every input particle and uses the original coordinate
% frame. The 100000, 316228, and 1000000 all-pairs cases dispatch up to
% 8192, 2048, and 1024 targets at a time. Batch costs are included.
% Barnes-Hut uses five warm-up frames per size. All pairs uses 5, 5, 2, 1,
% and 1 warm-up frames in order of increasing N.

scriptPath = fileparts(mfilename('fullpath'));
frames = readtable(fullfile(scriptPath, 'gravity_frames.csv'), 'TextType', 'string');
sizes = unique(frames.N);
methods = ["Barnes-Hut", "All pairs"];
stageNames = ["Bounds (AABB)", "Morton codes", "Morton radix sort", ...
    "Particle compaction", "Binary radix tree", "Octree offsets", ...
    "Octree construction", "Mass and moments", "Gravity evaluation", ...
    "Verlet integration"];
stageColumns = ["bounds_ms", "morton_ms", "sort_ms", "compact_ms", ...
    "radix_ms", "offsets_ms", "octree_ms", "moments_ms", ...
    "gravity_ms", "integrate_ms"];

assert(all(abs(sum(frames{:, stageColumns}, 2) - frames.gpu_ms) < 1e-4), ...
    'Stage times must add up to the total GPU time.');
meanGpu = zeros(numel(sizes), numel(methods));
meanWall = meanGpu;
sampleCounts = meanGpu;
stageMeans = zeros(numel(sizes), numel(stageNames), numel(methods));
for method = 1:numel(methods)
    for k = 1:numel(sizes)
        rows = frames.method == methods(method) & frames.N == sizes(k);
        assert(any(rows), 'Missing a particle count or gravity solver.');
        sampleCounts(k, method) = nnz(rows);
        meanGpu(k, method) = mean(frames.gpu_ms(rows));
        meanWall(k, method) = mean(frames.wall_ms(rows));
        stageMeans(k, :, method) = mean(frames{rows, stageColumns}, 1);
    end
end

% Tables of mean frame and stage times, all in milliseconds.
summary = array2table([repmat(sizes, numel(methods), 1), sampleCounts(:), ...
    meanGpu(:), meanWall(:), reshape(permute(stageMeans, [1 3 2]), [], numel(stageNames))], ...
    'VariableNames', ["N", "Frames", "GPU_ms", "Wall_ms", stageColumns]);
summary = addvars(summary, repelem(methods(:), numel(sizes)), ...
    'Before', 'N', 'NewVariableNames', 'Method');
disp(summary)

figure('Color', 'w', 'Position', [100 100 1420 760], 'Name', 'Gravity benchmark');
layout = tiledlayout(2, 3, 'TileSpacing', 'compact', 'Padding', 'compact');
totals = nexttile(layout, 1, [1 3]);
lineColors = [0.10 0.36 0.65; 0.78 0.31 0.13];
hold(totals, 'on')
for method = 1:numel(methods)
    loglog(totals, sizes, meanGpu(:, method), '-o', 'LineWidth', 1.8, ...
        'Color', lineColors(method, :), 'DisplayName', methods(method) + " GPU");
    loglog(totals, sizes, meanWall(:, method), '--x', 'LineWidth', 1.2, ...
        'Color', lineColors(method, :), 'DisplayName', methods(method) + " wall");
end
set(totals, 'XScale', 'log', 'YScale', 'log', 'XTick', sizes, ...
    'XTickLabel', compose("%d", sizes))
xlim(totals, [0.85 * sizes(1), 1.18 * sizes(end)])
grid(totals, 'on')
xlabel(totals, 'Initial particles')
ylabel(totals, 'Mean milliseconds per frame')
title(totals, 'Gravity simulation frame time')
legend(totals, 'Location', 'northwest')

bh = nexttile(layout, 4, [1 2]);
drawProfile(bh, stageMeans(:, :, 1), meanGpu(:, 1), sizes, ...
    stageNames, sampleCounts(:, 1), methods(1));
exact = nexttile(layout, 6);
drawProfile(exact, stageMeans(:, 9:10, 2), meanGpu(:, 2), sizes, ...
    stageNames(9:10), sampleCounts(:, 2), methods(2));
scale = colorbar(exact, 'eastoutside');
scale.Label.String = 'Percent of GPU frame';

function drawProfile(ax, timings, frameMs, sizes, stages, samples, method)
shares = 100 * timings ./ frameMs;
imagesc(ax, shares.', [0 100]);
colormap(ax, flipud(gray(256)) .* [0.83 0.85 0.87] + [0.08 0.10 0.13]);
ax.TickLength = [0 0];
ax.XTick = 1:numel(sizes);
ax.XTickLabel = compose("%d", sizes);
ax.YTick = 1:numel(stages);
ax.YTickLabel = stages;
ax.TickLabelInterpreter = 'none';
for k = 1:numel(sizes)
    for s = 1:numel(stages)
        ink = [0.08 0.10 0.15];
        if shares(k, s) >= 47
            ink = [1 1 1];
        end
        text(ax, k, s, sprintf('%.3g', timings(k, s)), ...
            'HorizontalAlignment', 'center', 'Color', ink, 'FontSize', 10);
    end
    text(ax, k, numel(stages) + 0.87, sprintf('n=%d', samples(k)), ...
        'HorizontalAlignment', 'center', 'Color', [0.26 0.29 0.35], 'FontSize', 9);
end
ylim(ax, [0.5, numel(stages) + 1.15]);
xlabel(ax, 'Initial particles')
title(ax, method + " GPU profile (ms)")
end
